#include "TCPIP.h"

#include <yars/util/YarsErrorHandler.h>

#include <algorithm>
#include <map>

#include <dlfcn.h>
#include <stdio.h>

#define __ACTUATORS_STRING "ACTUATORS"
#define __SENSORS_STRING "SENSORS"
#define __QUIT_STRING "QUIT"
#define __CONFIGURATION_STRING "CONFIGURATION"
#define __RESET_STRING "RESET"
#define __MESSAGE_STRING "MESSAGE"
#define __SEED_STRING "RANDOM SEED"
#define __SET_SOLVER_ITERATIONS_STRING "SET SOLVER ITERATIONS"
#define __GET_SOLVER_ITERATIONS_STRING "GET SOLVER ITERATIONS"
#define __SET_TARGET_STRING "SET TARGET"
#define __SET_PATH_STRING "SET PATH"
#define __GET_TARGET_STRING "GET TARGET"
#define __GET_PATH_STRING "GET PATH"

#define __ACTUATORS 1000
#define __SENSORS 1001
#define __QUIT 1002
#define __CONFIGURATION 1003
#define __RESET 1004
#define __MESSAGE 1005
#define __RANDOM_SEED 1006
#define __SET_SOLVER_ITERATIONS 1007
#define __GET_SOLVER_ITERATIONS 1008
#define __SET_TARGET 1010
#define __SET_PATH 1011
#define __GET_TARGET 1012
#define __GET_PATH 1013

// How long to wait for a client that has nothing more to say after QUIT
#define __QUIT_MILLISECONDS 1000

using namespace std;

// The last port for each first port to try. A client may wait for a number that
// it does not know yet, so a port is not used again after a reset.
static map<int, int> lastPorts;

// The controller is unloaded with each reset. This keeps lastPorts.
static void __stayLoaded()
{
  Dl_info self;
  if (dladdr((void *)&lastPorts, &self) != 0)
    dlopen(self.dli_fname, RTLD_LAZY | RTLD_NODELETE);
}

void TCPIP::update()
{
  try
  {
    __commands();
  }
  catch (const SocketClosed &e)
  {
    // After RESET and QUIT there is nothing left to talk about.
    if (!resetReceived && !quitReceived)
      YarsErrorHandler::push("TCPIP controller::update: the client is gone without RESET or QUIT (%s)", e.what());
  }
  catch (const SocketException &e)
  {
    YarsErrorHandler::push("TCPIP controller::update: %s", e.what());
  }
}

void TCPIP::__commands()
{
  if (isQuit())
    return;
  bool motorCommandsGiven = false;
  stringstream oss;
  string s;
  string message;
  vector<double> values;
  int iterations = 0;

  unsetStatus();
  seed = -1; // only what the client sends now

  if (log)
  {
    logFile << sensors[0];
    for (size_t i = 0; i < sensors.size(); i++)
      logFile << " " << sensors[i];
    logFile << endl;
    logFile.flush();
  }

  while (!motorCommandsGiven && !isQuit())
  {
    // RESET and QUIT are carried out after one more physics step. A controller
    // that is as fast as the physics is asked once more then. Older clients
    // answer, others only wait for the end.
    if (quitReceived && !socket.readable(__QUIT_MILLISECONDS))
      return;
    socket >> s;
    if (debug)
      cout << "received \"" << s << "\"" << endl;
    switch (commands[s])
    {
    case __ACTUATORS:
      if (debug)
        cout << "receiving motors" << endl;
      socket >> values;
      // Values that are missing stay as they were, those that are too many do nothing.
      copy_n(values.begin(), min(values.size(), motors.size()), motors.begin());
      if (debug)
      {
        cout << "motors: ";
        for (vector<double>::iterator i = motors.begin(); i != motors.end(); i++)
        {
          cout << *i << " ";
        }
        cout << endl;
      }
      motorCommandsGiven = true;
      break;
    case __SENSORS:
      if (debug)
      {
        cout << "sending sensors: ";
        for (vector<double>::iterator i = sensors.begin(); i != sensors.end(); i++)
        {
          cout << *i << " ";
        }
        cout << endl;
      }
      socket << sensors;
      break;
    case __RESET:
      if (debug)
        cout << "received reset" << endl;
      setReset();
      resetReceived = true;
      break;
    case __RANDOM_SEED:
      socket >> seed;
      if (debug)
        cout << "received random seed " << seed << endl;
      if (seed < 0)
        YarsErrorHandler::push("TCPIP controller::update: \"%s\" takes a whole number from 0 on, but received %d",
                               s.c_str(), seed);
      break;
    case __MESSAGE:
      if (debug)
        cout << "received message" << endl;
      socket >> message;
      if (debug)
        cout << "with content: \"" << message << "\"" << endl;
      clearOsd();
      addLine(message);
      break;
    case __SET_SOLVER_ITERATIONS:
      socket >> iterations;
      if (debug)
        cout << "received solver iterations " << iterations << endl;
      if (!isValidSolverIterations(iterations))
        YarsErrorHandler::push("TCPIP controller::update: \"%s\" takes a whole number from %d to %d, but received %d",
                               s.c_str(), MIN_SOLVER_ITERATIONS, MAX_SOLVER_ITERATIONS, iterations);
      setSolverIterations(iterations);
      break;
    case __GET_SOLVER_ITERATIONS:
      if (debug)
        cout << "sending solver iterations " << getSolverIterations() << endl;
      socket << getSolverIterations();
      break;
    case __SET_TARGET:
      socket >> values;
      if (debug)
        cout << "received a target with " << values.size() << " values" << endl;
      if (!Guide::isValidTarget(values))
        YarsErrorHandler::push("TCPIP controller::update: \"%s\" takes the velocity along x and y and a direction, or nothing, but received %d values or one that is no number",
                               s.c_str(), (int)values.size());
      setTarget(values);
      break;
    case __SET_PATH:
      socket >> values;
      if (debug)
        cout << "received a path with " << values.size() << " values" << endl;
      if (!Guide::isValidPath(values))
        YarsErrorHandler::push("TCPIP controller::update: \"%s\" takes x and y of 2 to %d points, or nothing, but received %d values or one that is no number",
                               s.c_str(), (int)Guide::MOST_PATH_VALUES / 2, (int)values.size());
      setPath(values);
      break;
    case __GET_TARGET:
      if (debug)
        cout << "sending the target" << endl;
      values = guide().target;
      socket << values;
      break;
    case __GET_PATH:
      if (debug)
        cout << "sending the path" << endl;
      values = guide().path ? *guide().path : vector<double>();
      socket << values;
      break;
    case __QUIT:
      if (debug)
        cout << "received quit" << endl;
      setQuit();
      quitReceived = true;
      break;
    case __CONFIGURATION:
      if (debug)
        cout << "sending configuration" << endl;
      __configuration();
      break;
    default:
      YarsErrorHandler::push("TCPIP controller::update: unknown command \"%s\"", s.c_str());
    }
  }

  if (log)
  {
    for (size_t i = 0; i < motors.size(); i++)
      logFile << " " << motors[i];
    logFile << endl;
    logFile.flush();
  }
}

void TCPIP::init()
{
  parameter.set("port", port, 4500);
  parameter.set("debug", debug, false);
  parameter.set("log", log, false);
  parameter.set("name", name, "TCP/IP communication");

  seed = -1; // not set
  resetReceived = false;
  quitReceived = false;

  if (log)
    logFile.open("tcpip_sensor_actuator.log");

  __stayLoaded();
  int &last = lastPorts[port];
  try
  {
    const int next = last == 0 || last == 65535 ? port : last + 1;
    try
    {
      port = socket.accept(next);
    }
    catch (const SocketException &)
    {
      if (next == port) throw;
      port = socket.accept(port); // the last numbers are taken, for example by another YARS: begin again
    }
  }
  catch (const SocketException &e)
  {
    YarsErrorHandler::push("TCPIP controller::init: %s", e.what());
  }
  last = port;
  cout << "opened port " << port << endl;

  if (debug)
  {
    cout << "------------------------------------------------------------" << endl;
    cout << "                  Communication Structure                   " << endl;
    cout << "------------------------------------------------------------" << endl;
    cout << endl;
    cout << "  Communicating on port: " << port << endl;

    if (sensorConfiguration.size() > 0)
    {
      cout << "  sensors: " << endl;
      for (unsigned int i = 0; i < sensorConfiguration.size(); i++)
      {
        cout << "    sensor name:      " << sensorConfiguration[i].name << endl;
        cout << "                      dimension: " << sensorConfiguration[i].dimension << endl;
      }
    }
    if (motorConfiguration.size() > 0)
    {
      cout << "  motors: " << endl;
      for (unsigned int i = 0; i < motorConfiguration.size(); i++)
      {
        cout << "    motor name:      " << motorConfiguration[i].name << endl;
        cout << "                     dimension: " << motorConfiguration[i].dimension << endl;
      }
    }
    cout << "------------------------------------------------------------" << endl
         << endl;
  }
  if (debug)
  {
    cout << "communication started" << endl;
  }

  commands[__ACTUATORS_STRING] = __ACTUATORS;
  commands[__SENSORS_STRING] = __SENSORS;
  commands[__QUIT_STRING] = __QUIT;
  commands[__CONFIGURATION_STRING] = __CONFIGURATION;
  commands[__RESET_STRING] = __RESET;
  commands[__MESSAGE_STRING] = __MESSAGE;
  commands[__SEED_STRING] = __RANDOM_SEED;
  commands[__SET_SOLVER_ITERATIONS_STRING] = __SET_SOLVER_ITERATIONS;
  commands[__GET_SOLVER_ITERATIONS_STRING] = __GET_SOLVER_ITERATIONS;
  commands[__SET_TARGET_STRING] = __SET_TARGET;
  commands[__SET_PATH_STRING] = __SET_PATH;
  commands[__GET_TARGET_STRING] = __GET_TARGET;
  commands[__GET_PATH_STRING] = __GET_PATH;

  if (debug)
    printSensorMotorConfiguration();
}

void TCPIP::__configuration()
{
  stringstream oss;
  oss << "INTEGER " << sizeof(int) << " bytes, little endian";
  string s_integer = oss.str();
  oss.str("");
  oss << "DOUBLE " << sizeof(double) << " bytes, little endian";
  string s_double = oss.str();
  socket << "BEGIN CONFIGURATION";
  socket << "BEGIN DATA TYPES";
  socket << s_integer;
  socket << s_double;
  socket << "END DATA TYPES";
  socket << "BEGIN ROBOT DATA";
  oss.str("");
  oss << "NAME " << name;
  string robotName = oss.str();
  socket << robotName;
  for (unsigned int i = 0; i < sensorConfiguration.size(); i++)
  {
    uint dimension = sensorConfiguration[i].dimension;
    socket << "BEGIN SENSOR";
    oss.str("");
    oss << "NAME " << sensorConfiguration[i].name;
    socket << oss.str();
    oss.str("");
    oss << "DIMENSION " << (int)dimension;
    socket << oss.str();
    for (uint j = 0; j < dimension; j++)
    {
      Domain d = sensorConfiguration[i].internal[j];
      string name = sensorConfiguration[i].names[j];
      if (name.size() > 0)
      {
        oss.str("");
        oss << "NAME " << name;
        socket << oss.str();
      }
      oss.str("");
      oss << "INTERNAL DOMAIN " << d.min << " " << d.max;
      socket << oss.str();
      oss.str("");
      d = sensorConfiguration[i].external[j];
      oss << "EXTERNAL DOMAIN " << d.min << " " << d.max;
      socket << oss.str();
    }
    socket << "END SENSOR";
  }
  for (unsigned int i = 0; i < motorConfiguration.size(); i++)
  {
    stringstream oss;
    uint dimension = motorConfiguration[i].dimension;
    socket << "BEGIN ACTUATOR";
    oss.str("");
    oss << "NAME " << motorConfiguration[i].name;
    socket << oss.str();
    oss.str("");
    oss << "DIMENSION " << dimension;
    socket << oss.str();
    oss.str("");
    for (uint j = 0; j < dimension; j++)
    {
      Domain d = motorConfiguration[i].internal[j];
      oss.str("");
      oss << "INTERNAL DOMAIN " << d.min << " " << d.max;
      socket << oss.str();
      oss.str("");
      d = motorConfiguration[i].external[j];
      oss << "EXTERNAL DOMAIN " << d.min << " " << d.max;
      socket << oss.str();
    }
    socket << "END ACTUATOR";
  }
  socket << "END ROBOT DATA";
  socket << "END CONFIGURATION";
}

void TCPIP::close()
{
  printf("***** TCPIP::close called\n");
  socket.close();
  if (log)
    logFile.close();
}

void TCPIP::reset()
{
  // TODO: send reset to client
}

// the class factories
extern "C" RobotController *create()
{
  printf("***** TCPIP::create called\n");
  TCPIP *b = new TCPIP();
  return (RobotController *)b;
}

extern "C" void destroy(RobotController *controller)
{
  printf("***** TCPIP::destroy called\n");
  // delete controller;
}
