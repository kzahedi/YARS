#include "NamedPipeController.h"
#include <stdio.h>

#include <algorithm>

#include <yars/util/YarsErrorHandler.h>

#define __ACTUATORS_STRING     "ACTUATORS"
#define __SENSORS_STRING       "SENSORS"
#define __QUIT_STRING          "QUIT"
#define __CONFIGURATION_STRING "CONFIGURATION"
#define __RESET_STRING         "RESET"
#define __SEED_STRING          "RANDOM SEED"
#define __SET_SOLVER_ITERATIONS_STRING "SET SOLVER ITERATIONS"
#define __GET_SOLVER_ITERATIONS_STRING "GET SOLVER ITERATIONS"
#define __SET_TARGET_STRING "SET TARGET"
#define __SET_PATH_STRING "SET PATH"
#define __GET_TARGET_STRING "GET TARGET"
#define __GET_PATH_STRING "GET PATH"

#define __ACTUATORS            1000
#define __SENSORS              1001
#define __QUIT                 1002
#define __CONFIGURATION        1003
#define __RESET                1004
#define __SET_SOLVER_ITERATIONS 1005
#define __GET_SOLVER_ITERATIONS 1006
#define __SET_TARGET 1010
#define __SET_PATH 1011
#define __GET_TARGET 1012
#define __GET_PATH 1013
#define __RANDOM_SEED          1007

// How long to wait for a client that has nothing more to say after QUIT
#define __QUIT_MILLISECONDS    1000

using namespace std;

void NamedPipeController::update()
{
  if(isQuit()) return;
  bool motorCommandsGiven = false;
  stringstream oss;
  string s;
  vector<double> values;
  int iterations = 0;

  unsetStatus();
  seed = -1; // only what the client sends now

  while(!motorCommandsGiven && !isQuit())
  {
    // QUIT is carried out after one more physics step. A controller that is as
    // fast as the physics is asked once more then. Older clients answer, others
    // only wait for the end.
    if(quitReceived && !pipe.readable(__QUIT_MILLISECONDS)) return;
    pipe >> s;
    switch(commands[s])
    {
      case __ACTUATORS:
        if(debug) cout << "receiving motors" << endl;
        pipe >> values;
        // Values that are missing stay as they were, those that are too many do nothing.
        copy_n(values.begin(), min(values.size(), motors.size()), motors.begin());
        if(debug)
        {
          cout << "values: ";
          for(vector<double>::iterator i = motors.begin(); i != motors.end(); i++)
          {
            cout << *i << " ";
          }
          cout << endl;
        }
        motorCommandsGiven = true;
        break;
      case __SENSORS:
        if(debug)
        {
          cout << "sending sensors: ";
          for(vector<double>::iterator i = sensors.begin(); i != sensors.end(); i++)
          {
            cout << *i << " ";
          }
          cout << endl;
        }
        pipe << sensors;
        break;
      case __RESET:
        if(debug) cout << "received reset" << endl;
        setReset();
        break;
      case __RANDOM_SEED:
        pipe >> seed;
        if(debug) cout << "received random seed " << seed << endl;
        if(seed < 0)
        {
          YarsErrorHandler::push("NamedPipeController controller::update: \"%s\" takes a whole number from 0 on, but received %d",
              s.c_str(), seed);
        }
        break;
      case __SET_SOLVER_ITERATIONS:
        pipe >> iterations;
        if(debug) cout << "received solver iterations " << iterations << endl;
        if(!isValidSolverIterations(iterations))
        {
          YarsErrorHandler::push("NamedPipeController controller::update: \"%s\" takes a whole number from %d to %d, but received %d",
              s.c_str(), MIN_SOLVER_ITERATIONS, MAX_SOLVER_ITERATIONS, iterations);
        }
        setSolverIterations(iterations);
        break;
      case __GET_SOLVER_ITERATIONS:
        if(debug) cout << "sending solver iterations " << getSolverIterations() << endl;
        pipe << getSolverIterations();
        break;
      case __SET_TARGET:
        pipe >> values;
        if (debug)
          cout << "received a target with " << values.size() << " values" << endl;
        if (!Guide::isValidTarget(values))
          YarsErrorHandler::push("NamedPipeController controller::update: \"%s\" takes the velocity along x and y and a direction, or nothing, but received %d values or one that is no number",
                                 s.c_str(), (int)values.size());
        setTarget(values);
        break;
      case __SET_PATH:
        pipe >> values;
        if (debug)
          cout << "received a path with " << values.size() << " values" << endl;
        if (!Guide::isValidPath(values))
          YarsErrorHandler::push("NamedPipeController controller::update: \"%s\" takes x and y of 2 to %d points, or nothing, but received %d values or one that is no number",
                                 s.c_str(), (int)Guide::MOST_PATH_VALUES / 2, (int)values.size());
        setPath(values);
        break;
      case __GET_TARGET:
        if (debug)
          cout << "sending the target" << endl;
        values = guide().target;
        pipe << values;
        break;
      case __GET_PATH:
        if (debug)
          cout << "sending the path" << endl;
        values = guide().path ? *guide().path : vector<double>();
        pipe << values;
        break;
      case __QUIT:
        if(debug) cout << "received quit" << endl;
        setQuit();
        quitReceived = true;
        break;
      case __CONFIGURATION:
        if(debug) cout << "sending configuration" << endl;
        __configuration();
        break;
      default:
        YarsErrorHandler::push("NamedPipeController controller::update: unknown command \"%s\"", s.c_str());
    }
  }
}

void NamedPipeController::init()
{
  parameter.set("debug", debug, false);
  parameter.set("name",  name,  "yars-pipe");

  seed         = -1; // not set
  quitReceived = false;

  if(debug)
  {
    cout << "------------------------------------------------------------" << endl;
    cout << "                  Communication Structure                   " << endl;
    cout << "------------------------------------------------------------" << endl;
    cout << endl;
    cout << "  Communicating on name pipe: " << name << endl;

    if(sensorConfiguration.size() > 0)
    {
      cout   << "  sensors: " << endl;
      for(unsigned int i = 0; i < sensorConfiguration.size(); i++)
      {
        cout << "    sensor name:      " << sensorConfiguration[i].name      << endl;
        cout << "                      dimension: " << sensorConfiguration[i].dimension << endl;
      }
    }
    if(motorConfiguration.size() > 0)
    {
      cout   << "  motors: " << endl;
      for(unsigned int i = 0; i < motorConfiguration.size(); i++)
      {
        cout << "    motor name:      " << motorConfiguration[i].name      << endl;
        cout << "                     dimension: " << motorConfiguration[i].dimension << endl;
      }
    }
    cout << "------------------------------------------------------------" << endl << endl;
  }

  if(debug)
  {
    cout << "communication started" << endl;
  }

  commands[__ACTUATORS_STRING]     = __ACTUATORS;
  commands[__SENSORS_STRING]       = __SENSORS;
  commands[__QUIT_STRING]          = __QUIT;
  commands[__CONFIGURATION_STRING] = __CONFIGURATION;
  commands[__RESET_STRING]         = __RESET;
  commands[__SEED_STRING]          = __RANDOM_SEED;
  commands[__SET_SOLVER_ITERATIONS_STRING] = __SET_SOLVER_ITERATIONS;
  commands[__GET_SOLVER_ITERATIONS_STRING] = __GET_SOLVER_ITERATIONS;
  commands[__SET_TARGET_STRING] = __SET_TARGET;
  commands[__SET_PATH_STRING] = __SET_PATH;
  commands[__GET_TARGET_STRING] = __GET_TARGET;
  commands[__GET_PATH_STRING] = __GET_PATH;

  if(debug) printSensorMotorConfiguration();

  pipe.init(name.c_str(), true);

}

void NamedPipeController::__configuration()
{
  stringstream oss;
  oss << "INTEGER " << sizeof(int) << " bytes, little endian";
  string s_integer = oss.str();
  oss.str("");
  oss << "DOUBLE " << sizeof(double) << " bytes, little endian";
  string s_double = oss.str();
  pipe << "BEGIN CONFIGURATION";
  pipe << "BEGIN DATA TYPES";
  pipe << s_integer;
  pipe << s_double;
  pipe << "END DATA TYPES";
  pipe << "BEGIN ROBOT DATA";
  oss.str("");
  oss << "NAME " << name;
  string robotName = oss.str();
  pipe << robotName;
  for(unsigned int i = 0; i < sensorConfiguration.size(); i++)
  {
    uint dimension = sensorConfiguration[i].dimension;
    pipe << "BEGIN SENSOR";
    oss.str("");
    oss << "NAME " << sensorConfiguration[i].name;
    pipe << oss.str();
    oss.str("");
    oss << "DIMENSION " << (int)dimension;
    pipe << oss.str();
    for(uint j = 0; j < dimension; j++)
    {
      Domain d = sensorConfiguration[i].internal[j];
      oss.str("");
      oss << "INTERNAL DOMAIN " << d.min << " " << d.max;
      pipe << oss.str();
      oss.str("");
      d = sensorConfiguration[i].external[j];
      oss << "EXTERNAL DOMAIN " << d.min << " " << d.max;
      pipe << oss.str();
    }
    pipe << "END SENSOR";
  }
  for(unsigned int i = 0; i < motorConfiguration.size(); i++)
  {
    stringstream oss;
    uint dimension = motorConfiguration[i].dimension;
    pipe << "BEGIN ACTUATOR";
    oss.str("");
    oss << "NAME " << motorConfiguration[i].name;
    pipe << oss.str();
    oss.str("");
    oss << "DIMENSION " << dimension;
    pipe << oss.str();
    oss.str("");
    for(uint j = 0; j < dimension; j++)
    {
      Domain d = motorConfiguration[i].internal[j];
      oss.str("");
      oss << "INTERNAL DOMAIN " << d.min << " " << d.max;
      pipe << oss.str();
      oss.str("");
      d = motorConfiguration[i].external[j];
      oss << "EXTERNAL DOMAIN " << d.min << " " << d.max;
      pipe << oss.str();
    }
    pipe << "END ACTUATOR";
  }
  pipe << "END ROBOT DATA";
  pipe << "END CONFIGURATION";
}



void NamedPipeController::close()
{
  // printf("***** NamedPipeController::close called\n");
  pipe.closePipe();
}

void NamedPipeController::reset()
{
  // TODO: send reset to client
}

// the class factories
extern "C" RobotController* create() {
  // printf("***** NamedPipeController::create called\n");
  NamedPipeController *b = new NamedPipeController();
  return (RobotController*)b;
}

extern "C" void destroy(RobotController* controller) {
  // printf("***** NamedPipeController::destroy called\n");
  // delete controller;
}

