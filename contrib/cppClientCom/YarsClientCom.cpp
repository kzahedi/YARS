#include "YarsClientCom.h"

#include <yars/util/YarsErrorHandler.h>

#include <sstream>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>

#include <condition_variable>
#include <deque>
#include <mutex>

using namespace std;

#define __NO_PORT -1

// YARS says a moment before it listens that a port is open, if it is an older one
#define __CONNECT_TRIES 500
#define __CONNECT_PAUSE 10000 // microseconds

// A YARS that was started here, and the ports that it has opened
class YarsProgram
{
  public:
    YarsProgram(FILE *output) : _output(output) {}

    // Prints what YARS prints until it ends, and looks for the ports. YARS would
    // stop if nobody read this.
    void read()
    {
      char *line = NULL;
      size_t size = 0;
      while(getline(&line, &size, _output) > 0)
      {
        cout << line << flush;
        const char *port = strstr(line, "--> port ");
        if(port != NULL) __add(atoi(port + strlen("--> port ")));
      }
      free(line);
      __add(__NO_PORT);
    }

    // Waits for the next port. __NO_PORT: YARS has ended.
    int nextPort()
    {
      unique_lock<mutex> lock(_mutex);
      _added.wait(lock, [this] { return !_ports.empty(); });
      int port = _ports.front();
      if(port != __NO_PORT) _ports.pop_front();
      return port;
    }

    void close()
    {
      pclose(_output);
    }

  private:
    void __add(int port)
    {
      lock_guard<mutex> lock(_mutex);
      _ports.push_back(port);
      _added.notify_one();
    }

    FILE*              _output;
    deque<int>         _ports;
    mutex              _mutex;
    condition_variable _added;
};

static void* read_stdout(void* yars)
{
  ((YarsProgram*)yars)->read();
  return NULL;
}


YarsClientCom::YarsClientCom()
{
  _port           = -1;
  _sizeOfDouble   = -1;
  _sizeOfInt      = -1;
  _end            = false;
  _reset          = false;
  _throwException = false;
  _yars           = NULL;
  YarsErrorHandler::instance();
}

void YarsClientCom::__fail(const string &message)
{
  if(_throwException) throw YarsClientComException(message);
  YarsErrorHandler::push(message);
}

void YarsClientCom::__talk(const std::function<void()> &f)
{
  try
  {
    f();
  }
  catch(const SocketException &e)
  {
    __fail(string("YarsClientCom: ") + e.what());
  }
}

bool YarsClientCom::end()
{
  return _end;
}

bool YarsClientCom::reset()
{
  return _reset;
}

void YarsClientCom::update() noexcept(false)
{
  __talk([this]
  {
    __sendMotorCommand();
    if(_reset) __connectAgain();
    __receiveSensorData();
  });
}

void YarsClientCom::init(const string host, const int port)
{
  _reset = false;
  _end   = false;
  __talk([&]
  {
    _socket.connect(host, port);
    __configuration();
  });
  // __printData();
}

void YarsClientCom::init(string workingDirectory, string xmlFile, string path)
{
  // cout << "chaining to working directory: " << workingDirectory << endl;
  chdir(workingDirectory.c_str());

  FILE *output = NULL;
  stringstream sst;
  sst << path << "yars " << xmlFile;
#if __APPLE__
  if((output = popen(sst.str().c_str(), "r+")) == NULL)
#else // __APPLE__
  if((output = popen(sst.str().c_str(), "r")) == NULL)
#endif // __APPLE__
  {
    cout << "Cannot open \"" << sst.str() << "\"" << endl;
    cout << "Error Nr.: " << errno << endl;
    exit(-1);
  }

  _yars = new YarsProgram(output);
  pthread_create(&_thread, NULL, read_stdout, (void*)_yars);

  _reset = false;
  _end   = false;
  __talk([this]
  {
    __connectToProgram();
    __configuration();
  });
}

void YarsClientCom::__connectToProgram()
{
  int port = _yars->nextPort();
  if(port == __NO_PORT) __fail("YarsClientCom: YARS ended before it opened a port");
  for(int i = 1; ; i++)
  {
    try
    {
      _socket.connect("127.0.0.1", port);
      return;
    }
    catch(const SocketException &e)
    {
      if(i == __CONNECT_TRIES) throw;
      usleep(__CONNECT_PAUSE);
    }
  }
}

// After RESET and the values of the actuators YARS closes the connection and
// waits at a new port. The robot is the same, so its configuration as well.
void YarsClientCom::__connectAgain()
{
  _socket.close();
  if(_yars == NULL)
  {
    __fail("YarsClientCom: after a reset YARS waits at a new port and prints its number. Call init with it.");
  }
  __connectToProgram();
  _reset = false;
}

void YarsClientCom::sendReset() noexcept(false)
{
  __talk([this] { _socket << "RESET"; });
  _reset = true;
}

void YarsClientCom::sendMessage(string message) noexcept(false)
{
  __talk([&]
  {
    _socket << "MESSAGE";
    _socket << message;
  });
}

void YarsClientCom::sendQuit() noexcept(false)
{
  __talk([this] { _socket << "QUIT"; });
  _socket.close();
  _end = true;
  if(_yars != NULL)
  {
    pthread_join(_thread, NULL); // until YARS has ended
    _yars->close();
    delete _yars;
    _yars = NULL;
  }
}

void YarsClientCom::setSolverIterations(int iterations) noexcept(false)
{
  __talk([&]
  {
    _socket << "SET SOLVER ITERATIONS";
    _socket << iterations;
  });
}

int YarsClientCom::getSolverIterations() noexcept(false)
{
  int iterations = 0;
  __talk([&]
  {
    _socket << "GET SOLVER ITERATIONS";
    _socket >> iterations;
  });
  return iterations;
}

void YarsClientCom::setTarget(const std::vector<double> &target) noexcept(false)
{
  std::vector<double> values = target;
  __talk([&]
  {
    _socket << "SET TARGET";
    _socket << values;
  });
}

std::vector<double> YarsClientCom::getTarget() noexcept(false)
{
  std::vector<double> values;
  __talk([&]
  {
    _socket << "GET TARGET";
    _socket >> values;
  });
  return values;
}

void YarsClientCom::setPath(const std::vector<double> &path) noexcept(false)
{
  std::vector<double> values = path;
  __talk([&]
  {
    _socket << "SET PATH";
    _socket << values;
  });
}

std::vector<double> YarsClientCom::getPath() noexcept(false)
{
  std::vector<double> values;
  __talk([&]
  {
    _socket << "GET PATH";
    _socket >> values;
  });
  return values;
}

void YarsClientCom::name(string *name)
{
  *name = _name;
}

void YarsClientCom::__printData()
{
  string conf;
  configuration(&conf);
  cout << conf << endl;
}

int YarsClientCom::sizeOfInt()
{
  return _sizeOfInt;
}

int YarsClientCom::sizeOfDouble()
{
  return _sizeOfDouble;
}

void YarsClientCom::__configuration() noexcept(false)
{
  _sensors.clear();
  _actuators.clear();
  _socket << string("CONFIGURATION");
  string string;
  _socket >> string;
  // cout << string << endl;
  if(string != "BEGIN CONFIGURATION")
  {
    if(_throwException) throw YarsClientComException("No configuration!");
  }
  while(string != "END CONFIGURATION")
  {
    _socket >> string;
    // cout << string << endl;
    if(string == "BEGIN DATA TYPES")
    {
      __readDataTypeSpecs();
    }
    if(string == "BEGIN ROBOT DATA")
    {
      __readRobotInformation();
    }
  }

  _nrOfActuatorValues = 0;
  _nrOfSensorValues   = 0;

  for(int i = 0; i < (int)_actuators.size(); i++) _nrOfActuatorValues += _actuators[i].dimension;
  for(int i = 0; i < (int)_sensors.size();   i++) _nrOfSensorValues   += _sensors[i].dimension;

  _sensorValues.clear();
  _sensorValues.resize(_nrOfSensorValues);

  _actuatorValues.clear();
  _actuatorValues.resize(_nrOfActuatorValues);
}

void YarsClientCom::__readDataTypeSpecs()
{
  string mystring;
  while(mystring != "END DATA TYPES")
  {
    _socket >> mystring;
    // cout << mystring  << endl;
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


void YarsClientCom::__readRobotInformation()
{
  string mystring;
  while(mystring != "END ROBOT DATA")
  {
    _socket >> mystring;
    // cout << mystring  << endl;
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
      __readActuatorInformation();
    }
  }
}

void YarsClientCom::__readRobotName(string s)
{
  _name = s.substr(s.find_first_of(" "), s.length());
}

void YarsClientCom::__readSensorInformation()
{
  string mystring;
  Sensor s;
  while(mystring != "END SENSOR")
  {
    _socket >> mystring;
    // cout << mystring  << endl;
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

void YarsClientCom::__readActuatorInformation()
{
  string mystring;
  Actuator j;
  while(mystring != "END ACTUATOR")
  {
    _socket >> mystring;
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
  _actuators.push_back(j);
}

void YarsClientCom::__setName(string s, string *name)
{
  *name = s.substr(s.find(" ") + 1, s.length());
}

void YarsClientCom::__setDomain(string s, std::vector<Domain> *domains)
{
  string values = s.substr(s.find(" ") + 1, s.length()); // cut away "ROBOT" or "MAPPED"
  values = values.substr(values.find(" ") + 1, values.length());  // cut away "DOMAIN"
  string lowerBound = values.substr(0, values.find(" "));
  string upperBound = values.substr(values.find(" ") + 1, values.length());
  Domain d(atof(lowerBound.c_str()), atof(upperBound.c_str()));
  domains->push_back(d);
}

void YarsClientCom::__setDimension(string s, Entity *e)
{
  string value = s.substr(s.find_first_of(" "), s.length());
  e->dimension = atoi(value.c_str());
  e->value.resize(e->dimension);
  // others will be pushed
}

unsigned int YarsClientCom::getActuatorDimension(int index) noexcept(false)
{
  if(index < 0 || index >= (int)_actuators.size())
  {
    if(_throwException) throw YarsClientComException("getActuatorDimension: Actuator index out of range.");
  }
  return _actuators[index].dimension;
}

unsigned int YarsClientCom::getSensorDimension(int index) noexcept(false)
{
  if(index < 0 || index >= (int)_sensors.size())
  {
    if(_throwException) throw YarsClientComException("getSensorDimension: Sensor index out of range.");
  }

  return _sensors[index].dimension;
}

void YarsClientCom::getActuatorName(int index, string *name) noexcept(false)
{
  if(index < 0 || index >= (int)_actuators.size())
  {
    if(_throwException) throw YarsClientComException("getActuatorName: Actuator index out of range.");
  }

  *name = _actuators[index].name;
}

void YarsClientCom::getSensorName(int index, string *name) noexcept(false)
{
  if(index < 0 || index >= (int)_sensors.size())
  {
    if(_throwException) throw YarsClientComException("getSensorName: Sensor index out of range.");
  }

  *name = _sensors[index].name;
}

void YarsClientCom::setActuatorValue(int actuatorIndex, float value)
{
  setActuatorValue(actuatorIndex, (double)value);
}

void YarsClientCom::setActuatorValue(int actuatorIndex, double value)
{
  // if(actuatorIndex < 0 || actuatorIndex >= (int)_actuators.size())
  // {
    // throw YarsClientComException("setActuatorValue: Actuator index out of range.");
  // }
  // if(valueIndex >= (int)_actuators[actuatorIndex].dimension)
  // {
    // throw YarsClientComException("setActuatorValue: Value index out of range.");
  // }
  // if(valueIndex >= (int)_actuators[actuatorIndex].value.size() )
  // {
    // _actuators[actuatorIndex].value.resize(_actuators[actuatorIndex].dimension);
  // }

  // Domain d = _actuators[actuatorIndex].robotDomain[valueIndex];

  // d.cut(&value);

  // _actuators[actuatorIndex].value[valueIndex] = value;
  _actuatorValues[actuatorIndex] = value;
}

double YarsClientCom::getSensorValue(int sensorIndex)
{
  // if(sensorIndex < 0 || sensorIndex >= (int)_sensors.size())
  // {
    // throw YarsClientComException("getSensorValue: Sensor index out of range.");
  // }
  // if(valueIndex >= (int)_sensors[sensorIndex].dimension)
  // {
    // throw YarsClientComException("getSensorValue: Value index out of range.");
  // }
  // if(valueIndex >= (int)_sensors[sensorIndex].value.size() )
  // {
    // _sensors[sensorIndex].value.resize(_sensors[sensorIndex].dimension);
  // }

  return _sensorValues[sensorIndex];

  // *value = _sensors[sensorIndex].value[valueIndex];
}

void YarsClientCom::getActuatorRobotDomain(Domain *d, int actuatorIndex, int valueIndex) noexcept(false)
{
  if(actuatorIndex < 0 || actuatorIndex >= (int)_actuators.size())
  {
    if(_throwException) throw YarsClientComException("getActuatorRobotDomain: Actuator index out of range.");
  }
  if(valueIndex < 0 || valueIndex >= (int)_actuators[actuatorIndex].dimension)
  {
    if(_throwException) throw YarsClientComException("getActuatorRobotDomain: Value index out of range.");
  }
  *d = _actuators[actuatorIndex].robotDomain[valueIndex];
}

void YarsClientCom::getSensorRobotDomain(Domain *d, int sensorIndex, int valueIndex) noexcept(false)
{
  if(sensorIndex < 0 || sensorIndex >= (int)_sensors.size())
  {
    if(_throwException) throw YarsClientComException("getSensorRobotDomain: Sensor index out of range.");
  }
  if(valueIndex >= (int)_sensors[sensorIndex].dimension)
  {
    if(_throwException) throw YarsClientComException("getSensorRobotDomain: Value index out of range.");
  }

  *d = _sensors[sensorIndex].robotDomain[valueIndex];
}

void YarsClientCom::getActuatorMappedDomain(Domain *d, int actuatorIndex, int valueIndex) noexcept(false)
{
  if(actuatorIndex < 0 || actuatorIndex >= (int)_actuators.size())
  {
    if(_throwException) throw YarsClientComException("getActuatorMappedDomain: Actuator index out of range.");
  }
  if(valueIndex < 0 || valueIndex >= (int)_actuators[actuatorIndex].dimension)
  {
    if(_throwException) throw YarsClientComException("getActuatorMappedDomain: Value index out of range.");
  }

  *d = _actuators[actuatorIndex].domain[valueIndex];
}

void YarsClientCom::getSensorMappedDomain(Domain *d, int sensorIndex, int valueIndex) noexcept(false)
{
  if(sensorIndex < 0 || sensorIndex >= (int)_sensors.size())
  {
    if(_throwException) throw YarsClientComException("getSensorMappedDomain: Sensor index out of range.");
  }
  if(valueIndex >= (int)_sensors[sensorIndex].dimension)
  {
    if(_throwException) throw YarsClientComException("getSensorMappedDomain: Value index out of range.");
  }

  *d = _sensors[sensorIndex].domain[valueIndex];
}


void YarsClientCom::__sendMotorCommand() noexcept(false)
{
  // std::vector<double> values;
  // for(std::vector<Actuator>::iterator i = _actuators.begin(); i != _actuators.end(); i++)
  // {
    // for(std::vector<double>::iterator d = i->value.begin(); d != i->value.end(); d++)
    // {
      // values.push_back(*d);
    // }
  // }
  // cout << "Sending actuator values:";
  // for(int i = 0; i < (int)_actuatorValues.size(); i++) cout << " " << _actuatorValues[i];
  // cout << endl;
  _socket << "ACTUATORS";
  _socket << _actuatorValues;
}

void YarsClientCom::__receiveSensorData() noexcept(false)
{
  _socket << "SENSORS";
  _socket >> _sensorValues;
  // int index = 0;
  // for(std::vector<Sensor>::iterator i = _sensors.begin(); i != _sensors.end(); i++)
  // {
    // for(std::vector<double>::iterator d = i->value.begin(); d != i->value.end(); d++)
    // {
      // *d = values[index];
      // index++;
    // }
  // }
}

void YarsClientCom::configuration(string *configurationString)
{
  stringstream oss;
  oss << "integer: " << _sizeOfInt << endl;
  oss << "double:  " << _sizeOfDouble << endl;
  oss << "Sensors: (" << _sensors.size() << ")" << endl;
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

  oss << "Actuators (" << _actuators.size() << "): " << endl;
  for(std::vector<Actuator>::iterator i = _actuators.begin(); i != _actuators.end(); i++)
  {
    oss << "  Actuator name:       " << i->name << endl;
    oss << "    Actuator dimension:  " << i->dimension << endl;
    oss << "    Actuator domain:     " << endl;
    for(std::vector<Domain>::iterator d = i->domain.begin(); d != i->domain.end(); d++)
    {
      oss << "      [" << d->min << ", " << d->max << "]"  << endl;
    }
    oss << "    Actuator robot domain: " << endl;
    for(std::vector<Domain>::iterator d = i->robotDomain.begin(); d != i->robotDomain.end(); d++)
    {
      oss << "      [" << d->min << ", " << d->max << "]"  << endl;
    }
  }
  *configurationString = oss.str();
}

void YarsClientCom::data(string *dataString)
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
  for(std::vector<Actuator>::iterator i = _actuators.begin(); i != _actuators.end(); i++)
  {
    oss << "  Actuator name:       " << i->name << endl;
    oss << "    Values:  ";
    for(std::vector<double>::iterator d = i->value.begin(); d != i->value.end(); d++)
    {
      oss << (*d) << " ";
    }
    oss << endl;
  }
  *dataString = oss.str();
}

int YarsClientCom::numberOfActuators()
{
  return _actuators.size();
}

int YarsClientCom::numberOfSensors()
{
  return _sensors.size();
}

int YarsClientCom::numberOfActuatorsValues()
{
  return _nrOfActuatorValues;
}

int YarsClientCom::numberOfSensorsValues()
{
  return _nrOfSensorValues;
}

void YarsClientCom::throwException(bool throwException)
{
  _throwException = throwException;
}

void YarsClientCom::printSensorMotorConfiguration()
{
  cout << "Actuator: " << endl;
  int index = 0;
  for(vector<Actuator>::iterator a = _actuators.begin(); a != _actuators.end(); a++)
  {
    for(int i = 0; i < (*a).dimension; i++)
    {
      cout << "Actuator " << (index++) << ": " << (*a).name << " dimension " << i << endl;
    }
  }

  index = 0;
  cout << "Sensor: " << endl;
  for(vector<Sensor>::iterator s = _sensors.begin(); s != _sensors.end(); s++)
  {
    for(int i = 0; i < (*s).dimension; i++)
    {
      cout << "Sensor " << (index++) << ": " << (*s).name << " dimension " << i << endl;
    }
  }
}
