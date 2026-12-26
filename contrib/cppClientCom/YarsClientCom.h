#ifndef __YARS_CLIENT_COM_H__
#define __YARS_CLIENT_COM_H__

#include <yars/util/Socket.h>
#include <yars/types/Domain.h>

#include <string>
#include <exception>
#include <functional>
#include <iostream>
#include <fstream>

#include <pthread.h>
#include <stdio.h>


using namespace std;

class YarsClientComException : public exception
{
  public:
    explicit YarsClientComException(const string& what)
      :
        m_what(what)
  {}

    virtual ~YarsClientComException() throw() {}

    virtual const char * what() const throw()
    {
      return m_what.c_str();
    }

    virtual void message() const throw()
    {
      cerr << "YarsClientComException: " << m_what << endl;
    }

  private:
    string m_what;
};


class Entity
{
  public:
    Entity()
    {
      name = "";
      dimension = 0;
      domain.clear();
      value.clear();
    };

    string name;
    unsigned int dimension;
    std::vector<Domain> domain;
    std::vector<double> value;        // values only delivered in (mapped) domain
    std::vector<Domain> robotDomain; // just to read out, nothing else
};

class Sensor : public Entity
{ };

class Actuator : public Entity
{ };

class YarsProgram;

// If something goes wrong with the connection, all functions that talk to YARS
// end the program with a message, or throw a YarsClientComException, see
// throwException.
class YarsClientCom
{
  public:
    YarsClientCom();

    // Connects to a YARS that runs already. YARS opens a new port with each
    // reset, and here only the caller can know its number: the first update()
    // after sendReset() closes the connection and throws. Then call init again
    // with the port that YARS has printed.
    void init(const string host="localhost", const int port=9500);

    // Starts YARS and connects to it, after a reset as well.
    void init(string workingDirectory, string xmlFile, string path="");

    unsigned int getActuatorDimension(int)          noexcept(false);
    void getActuatorName(int, string*)              noexcept(false);
    void getActuatorRobotDomain(Domain*, int, int)  noexcept(false);
    void getActuatorMappedDomain(Domain*, int, int) noexcept(false);
    void setActuatorValue(int, double);
    void setActuatorValue(int, float);

    unsigned int getSensorDimension(int)            noexcept(false);
    void getSensorName(int, string*)                noexcept(false);
    void getSensorRobotDomain(Domain*, int, int)    noexcept(false);
    void getSensorMappedDomain(Domain*, int, int)   noexcept(false);
    double getSensorValue(int);

    void sendMessage(string) noexcept(false);

    // Sends the values of the actuators and receives those of the sensors. After
    // sendReset() YARS starts the robots again in between.
    void update() noexcept(false);

    int  sizeOfInt();
    int  sizeOfDouble();

    bool end();   // sendQuit() was called
    bool reset(); // sendReset() was called, but not yet update()

    void sendReset() noexcept(false);
    void sendQuit() noexcept(false);

    // How often the solver goes over all joints and contacts within one physics
    // step, from the next physics step on. YARS ends with a message if the
    // number is not from 1 to 10000.
    void setSolverIterations(int iterations) noexcept(false);
    int  getSolverIterations() noexcept(false);

    // Where the robot shall go, drawn on the ground: the velocity along x and y in
    // m/s and where the front shall point, in degrees; and x and y of each point of
    // a path in m. Empty vectors take them away.
    void setTarget(const std::vector<double> &target) noexcept(false);
    void setPath(const std::vector<double> &path) noexcept(false);
    std::vector<double> getTarget() noexcept(false);
    std::vector<double> getPath() noexcept(false);

    void name(string *name);
    void configuration(string *configurationString);
    void data(string *dataString);

    int numberOfActuators();
    int numberOfSensors();

    int numberOfActuatorsValues();
    int numberOfSensorsValues();

    void printSensorMotorConfiguration();

    void throwException(bool);

  private:
    void __sendMotorCommand()  noexcept(false);
    void __receiveSensorData() noexcept(false);
    void __configuration()     noexcept(false);
    void __printData();
    void __readActuatorInformation();
    void __readSensorInformation();
    void __readRobotInformation();
    void __readDataTypeSpecs();
    void __readRobotName(string s);

    void __setName(string s, string *name);
    void __setDomain(string s, std::vector<Domain> *d);
    void __setDimension(string s, Entity *e);

    void __talk(const std::function<void()> &f);
    void __fail(const string &message);
    void __connectToProgram();
    void __connectAgain();

    YarsProgram*          _yars; // NULL if it was not started here
    Socket                _socket;
    bool                  _end;
    bool                  _reset;
    int                   _port;
    int                   _sizeOfDouble;
    int                   _sizeOfInt;
    pthread_t             _thread; // reads what YARS prints
    std::vector<Actuator> _actuators;
    std::vector<Sensor>   _sensors;
    string                _name;
    string                _options;
    string                _workingDirectory;

    int                   _nrOfActuatorValues;
    int                   _nrOfSensorValues;
    bool                  _throwException;

    std::vector<double>    _actuatorValues;
    std::vector<double>    _sensorValues;
};

#endif // __YARS_CLIENT_COM_H__
