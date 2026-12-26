#include "YarsNamedPipeCom.h"

#include <yars/util/YarsErrorHandler.h>

#include <stdlib.h>

#include <sstream>

using namespace std;


YarsNamedPipeCom::YarsNamedPipeCom()
{
  _sizeOfInt    = -1;
  _sizeOfDouble = -1;
  _end          = false;
  _reset        = false;
  YarsErrorHandler::instance();
}

bool YarsNamedPipeCom::end()
{
  return _end;
}

bool YarsNamedPipeCom::reset()
{
  return _reset;
}

void YarsNamedPipeCom::update()
{
  __sendMotorCommand();
  if(_reset)
  {
    // YARS resets after these values, or, if the controller is as fast as the
    // physics, after the next ones. If they are not needed they are lost with
    // the pipe.
    __sendMotorCommand();
    _namedPipe.reopen();
    _reset = false;
  }
  __receiveSensorData();
}


void YarsNamedPipeCom::init(const string name)
{
  _namedPipe.init(name.c_str(), false);
  __configuration();
  __printData();
}

void YarsNamedPipeCom::sendReset()
{
  _namedPipe << "RESET";
  _reset = true;
}

void YarsNamedPipeCom::sendQuit()
{
  _namedPipe << "QUIT";
  _end = true;
}

void YarsNamedPipeCom::setSolverIterations(int iterations)
{
  _namedPipe << "SET SOLVER ITERATIONS";
  _namedPipe << iterations;
}

int YarsNamedPipeCom::getSolverIterations()
{
  int iterations = 0;
  _namedPipe << "GET SOLVER ITERATIONS";
  _namedPipe >> iterations;
  return iterations;
}

void YarsNamedPipeCom::setTarget(const std::vector<double> &target)
{
  std::vector<double> values = target;
  _namedPipe << "SET TARGET";
  _namedPipe << values;
}

std::vector<double> YarsNamedPipeCom::getTarget()
{
  std::vector<double> values;
  _namedPipe << "GET TARGET";
  _namedPipe >> values;
  return values;
}

void YarsNamedPipeCom::setPath(const std::vector<double> &path)
{
  std::vector<double> values = path;
  _namedPipe << "SET PATH";
  _namedPipe << values;
}

std::vector<double> YarsNamedPipeCom::getPath()
{
  std::vector<double> values;
  _namedPipe << "GET PATH";
  _namedPipe >> values;
  return values;
}

void YarsNamedPipeCom::name(string *name)
{
  *name = _name;
}

void YarsNamedPipeCom::__printData()
{
  string conf;
  configuration(&conf);
  cout << conf << endl;
}

int YarsNamedPipeCom::sizeOfInt()
{
  return _sizeOfInt;
}

int YarsNamedPipeCom::sizeOfDouble()
{
  return _sizeOfDouble;
}

void YarsNamedPipeCom::__configuration()
{
  _namedPipe << string("CONFIGURATION");
  string string;
  _namedPipe >> string;
  if(string != "BEGIN CONFIGURATION")
  {
    cerr << "No configuration!" << endl;
    exit(-1);
  }
  while(string != "END CONFIGURATION")
  {
    _namedPipe >> string;
    if(string == "BEGIN DATA TYPES")
    {
      __readDataTypeSpecs();
    }
    if(string == "BEGIN ROBOT DATA")
    {
      __readRobotInformation();
    }
  }
}

void YarsNamedPipeCom::__readDataTypeSpecs()
{
  string mystring;
  while(mystring != "END DATA TYPES")
  {
    _namedPipe >> mystring;
    if(mystring.find("INTEGER") == 0)
    {
      string s = mystring.substr(mystring.find_first_of(" "), mystring.length());
      s = s.substr(0, s.find_first_of("bytes"));
      _sizeOfInt = atoi(s.c_str());
    }
    if(mystring.find("DOUBLE") == 0)
    {
      string s = mystring.substr(mystring.find_first_of(" "), mystring.length());
      s = s.substr(0, s.find_first_of("bytes"));
      _sizeOfDouble = atof(s.c_str());
    }
  }
}


void YarsNamedPipeCom::__readRobotInformation()
{
  string mystring;
  while(mystring != "END ROBOT DATA")
  {
    _namedPipe >> mystring;
    if(mystring.find("NAME ") == 0)
    {
      __readRobotName(mystring);
    }
    if(mystring.find("BEGIN SENSOR") == 0)
    {
      __readSensorInformation();
    }
    if(mystring.find("BEGIN ACTUATOR") == 0)
    {
      __readJointInformation();
    }
  }
}

void YarsNamedPipeCom::__readRobotName(string s)
{
  _name = s.substr(s.find_first_of(" "), s.length());
}

void YarsNamedPipeCom::__readSensorInformation()
{
  string mystring;
  Sensor s;
  while(mystring != "END SENSOR")
  {
    _namedPipe >> mystring;
    if(mystring.find("NAME") == 0)
    {
      __setName(mystring, &(s.name));
    }
    if(mystring.find("DIMENSION") == 0)
    {
      __setDimension(mystring, &(s));
    }
    if(mystring.find("INTERNAL DOMAIN") == 0)
    {
      __setDomain(mystring, &(s.robotDomain));
    }
    if(mystring.find("EXTERNAL DOMAIN") == 0)
    {
      __setDomain(mystring, &(s.domain));
    }
  }
  _sensors.push_back(s);
}

void YarsNamedPipeCom::__readJointInformation()
{
  string mystring;
  Joint j;
  while(mystring != "END ACTUATOR")
  {
    _namedPipe >> mystring;
    if(mystring.find("NAME") == 0)
    {
      __setName(mystring, &(j.name));
    }
    if(mystring.find("DIMENSION") == 0)
    {
      __setDimension(mystring, &(j));
    }
    if(mystring.find("INTERNAL DOMAIN") == 0)
    {
      __setDomain(mystring, &(j.robotDomain));
    }
    if(mystring.find("EXTERNAL DOMAIN") == 0)
    {
      __setDomain(mystring, &(j.domain));
    }
  }
  _joints.push_back(j);
}
void YarsNamedPipeCom::__setName(string s, string *name)
{
  *name = s.substr(s.find(" ") + 1, s.length());
}


void YarsNamedPipeCom::__setDomain(string s, std::vector<Domain> *domains)
{
  string values = s.substr(s.find(" ") + 1, s.length()); // cut away "ROBOT" or "MAPPED"
         values = values.substr(values.find(" ") + 1, values.length());  // cut away "DOMAIN"
  string lowerBound = values.substr(0, values.find(" "));
  string upperBound = values.substr(values.find(" ") + 1, values.length());
  Domain d(atof(lowerBound.c_str()), atof(upperBound.c_str()));
  domains->push_back(d);
}

void YarsNamedPipeCom::__setDimension(string s, Entity *e)
{
  string value = s.substr(s.find_first_of(" "), s.length());
  e->dimension = atoi(value.c_str());
  e->value.resize(e->dimension);
  // others will be pushed
}

unsigned int YarsNamedPipeCom::getJointDimension(int index)
{
  if(index < 0 || index >= (int)_joints.size())
  {
    cerr << "getJointDimension: Joint index out of range." << endl;
    exit(-1);
  }
  return _joints[index].dimension;
}

unsigned int YarsNamedPipeCom::getSensorDimension(int index)
{
  if(index < 0 || index >= (int)_sensors.size())
  {
    cerr << "getSensorDimension: Sensor index out of range." << endl;
    exit(-1);
  }

  return _sensors[index].dimension;
}

void YarsNamedPipeCom::getJointName(int index, string *name)
{
  if(index < 0 || index >= (int)_joints.size())
  {
    cerr << "getJointName: Joint index out of range." << endl;
    exit(-1);
  }

  *name = _joints[index].name;
}

void YarsNamedPipeCom::getSensorName(int index, string *name)
{
  if(index < 0 || index >= (int)_sensors.size())
  {
    cerr << "getSensorName: Sensor index out of range." << endl;
    exit(-1);
  }

  *name = _sensors[index].name;
}

void YarsNamedPipeCom::setJointValue(double value, int jointIndex, int valueIndex)
{
  if(jointIndex < 0 || jointIndex >= (int)_joints.size())
  {
    cerr << "setJointValue: Joint index out of range." << endl;
    exit(-1);
  }
  if(valueIndex >= (int)_joints[jointIndex].dimension)
  {
    cerr << "setJointValue: Value index out of range." << endl;
    exit(-1);
  }
  if(valueIndex >= (int)_joints[jointIndex].value.size() )
  {
    _joints[jointIndex].value.resize(_joints[jointIndex].dimension);
  }

  Domain d = _joints[jointIndex].robotDomain[valueIndex];

  d.cut(&value);

  _joints[jointIndex].value[valueIndex] = value;
}

void YarsNamedPipeCom::getSensorValue(double *value, int sensorIndex, int valueIndex)
{
  if(sensorIndex < 0 || sensorIndex >= (int)_sensors.size())
  {
    cerr << "getSensorValue: Sensor index out of range." << endl;
    exit(-1);
  }
  if(valueIndex >= (int)_sensors[sensorIndex].dimension)
  {
    cerr << "getSensorValue: Value index out of range." << endl;
    exit(-1);
  }
  if(valueIndex >= (int)_sensors[sensorIndex].value.size() )
  {
    _sensors[sensorIndex].value.resize(_sensors[sensorIndex].dimension);
  }

  *value = _sensors[sensorIndex].value[valueIndex];
}

void YarsNamedPipeCom::getJointRobotDomain(Domain *d, int jointIndex, int valueIndex)
{
  if(jointIndex < 0 || jointIndex >= (int)_joints.size())
  {
    cerr << "getJointRobotDomain: Joint index out of range." << endl;
    exit(-1);
  }
  if(valueIndex < 0 || valueIndex >= (int)_joints[jointIndex].dimension)
  {
    cerr << "getJointRobotDomain: Value index out of range." << endl;
    exit(-1);
  }
  *d = _joints[jointIndex].robotDomain[valueIndex];
}

void YarsNamedPipeCom::getSensorRobotDomain(Domain *d, int sensorIndex, int valueIndex)
{
  if(sensorIndex < 0 || sensorIndex >= (int)_sensors.size())
  {
    cerr << "getSensorRobotDomain: Sensor index out of range." << endl;
    exit(-1);
  }
  if(valueIndex >= (int)_sensors[sensorIndex].dimension)
  {
    cerr << "getSensorRobotDomain: Value index out of range." << endl;
    exit(-1);
  }

  *d = _sensors[sensorIndex].robotDomain[valueIndex];
}

void YarsNamedPipeCom::getJointMappedDomain(Domain *d, int jointIndex, int valueIndex)
{
  if(jointIndex < 0 || jointIndex >= (int)_joints.size())
  {
    cerr << "getJointMappedDomain: Joint index out of range." << endl;
    exit(-1);
  }
  if(valueIndex < 0 || valueIndex >= (int)_joints[jointIndex].dimension)
  {
    cerr << "getJointMappedDomain: Value index out of range." << endl;
    exit(-1);
  }

  *d = _joints[jointIndex].domain[valueIndex];
}

void YarsNamedPipeCom::getSensorMappedDomain(Domain *d, int sensorIndex, int valueIndex)
{
  if(sensorIndex < 0 || sensorIndex >= (int)_sensors.size())
  {
    cerr << "getSensorMappedDomain: Sensor index out of range." << endl;
    exit(-1);
  }
  if(valueIndex >= (int)_sensors[sensorIndex].dimension)
  {
    cerr << "getSensorMappedDomain: Value index out of range." << endl;
    exit(-1);
  }

  *d = _sensors[sensorIndex].domain[valueIndex];
}


void YarsNamedPipeCom::__sendMotorCommand()
{
  _namedPipe << "ACTUATORS";
  std::vector<double> values;
  for(std::vector<Joint>::iterator i = _joints.begin(); i != _joints.end(); i++)
  {
    for(std::vector<double>::iterator d = i->value.begin(); d != i->value.end(); d++)
    {
      values.push_back(*d);
    }
  }
  _namedPipe << values;
}

void YarsNamedPipeCom::__receiveSensorData()
{
  std::vector<double> values;
  _namedPipe << "SENSORS";
  _namedPipe >> values;
  int index = 0;
  for(std::vector<Sensor>::iterator i = _sensors.begin(); i != _sensors.end(); i++)
  {
    for(std::vector<double>::iterator d = i->value.begin(); d != i->value.end(); d++)
    {
      *d = values[index];
      index++;
    }
  }
}

void YarsNamedPipeCom::configuration(string *configurationString)
{
  stringstream oss;
  oss << "integer: " << _sizeOfInt << endl;
  oss << "double:  " << _sizeOfDouble << endl;
  oss << "Sensors:   " << endl;
  for(std::vector<Sensor>::iterator i = _sensors.begin(); i != _sensors.end(); i++)
  {
    oss << "  Sensor name:       " << i->name << endl;
    oss << "    Sensor dimension:  " << i->dimension << endl;
    oss << "    Sensor domain:     " << endl;
    for(std::vector<Domain>::iterator d = i->domain.begin(); d != i->domain.end(); d++)
    {
      oss << "      [" << d->min << ", " << d->max << "]"  << endl;
    }
    oss << "    Sensor robot domain: " << endl;
    for(std::vector<Domain>::iterator d = i->robotDomain.begin(); d != i->robotDomain.end(); d++)
    {
      oss << "      [" << d->min << ", " << d->max << "]"  << endl;
    }
  }
  for(std::vector<Joint>::iterator i = _joints.begin(); i != _joints.end(); i++)
  {
    oss << "  Joint name:       " << i->name << endl;
    oss << "    Joint dimension:  " << i->dimension << endl;
    oss << "    Joint domain:     " << endl;
    for(std::vector<Domain>::iterator d = i->domain.begin(); d != i->domain.end(); d++)
    {
      oss << "      [" << d->min << ", " << d->max << "]"  << endl;
    }
    oss << "    Joint robot domain: " << endl;
    for(std::vector<Domain>::iterator d = i->robotDomain.begin(); d != i->robotDomain.end(); d++)
    {
      oss << "      [" << d->min << ", " << d->max << "]"  << endl;
    }
  }
  *configurationString = oss.str();
}

void YarsNamedPipeCom::data(string *dataString)
{
  stringstream oss;
  oss.width(8);
  oss.setf(ios::fixed,ios::floatfield);
  for(std::vector<Sensor>::iterator i = _sensors.begin(); i != _sensors.end(); i++)
  {
    oss << "  Sensor name:       " << i->name << endl;
    oss << "    Values:  ";
    for(std::vector<double>::iterator d = i->value.begin(); d != i->value.end(); d++)
    {
      oss << (*d) << " ";
    }
    oss << endl;
  }
  for(std::vector<Joint>::iterator i = _joints.begin(); i != _joints.end(); i++)
  {
    oss << "  Joint name:       " << i->name << endl;
    oss << "    Values:  ";
    for(std::vector<double>::iterator d = i->value.begin(); d != i->value.end(); d++)
    {
      oss << (*d) << " ";
    }
    oss << endl;
  }
  *dataString = oss.str();
}

int YarsNamedPipeCom::numberOfJoints()
{
  return _joints.size();
}

int YarsNamedPipeCom::numberOfSensors()
{
  return _sensors.size();
}
