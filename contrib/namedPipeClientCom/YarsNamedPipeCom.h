#ifndef __YARS_CLIENT_COM_H__
#define __YARS_CLIENT_COM_H__

#include <yars/util/NamedPipe.h>
#include <yars/types/Domain.h>

#include <string>
#include <exception>
#include <iostream>
#include <fstream>

using namespace std;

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

class Joint : public Entity
{ };

class YarsNamedPipeCom
{
  public:
    YarsNamedPipeCom();

    void init(const string name);

    unsigned int getJointDimension(int index);
    unsigned int getSensorDimension(int index);

    void getJointName(int index,  string *name);
    void getSensorName(int index, string *name);

    void setJointValue(double value,       int jointIndex,  int valueIndex = 0);
    void getSensorValue(double *value,     int sensorIndex, int valueIndex = 0);

    void getJointRobotDomain(Domain   *d, int jointIndex,  int valueIndex = 0);
    void getSensorRobotDomain(Domain  *d, int sensorIndex, int valueIndex = 0);

    void getJointMappedDomain(Domain  *d, int jointIndex,  int valueIndex = 0);
    void getSensorMappedDomain(Domain *d, int sensorIndex, int valueIndex = 0);

    // Sends the values of the joints and receives those of the sensors. After
    // sendReset() it also waits until YARS has started the robots again and
    // opens the new pipes.
    void update();

    int  sizeOfInt();
    int  sizeOfDouble();

    bool end();   // sendQuit() was called
    bool reset(); // sendReset() was called, but not yet update()

    void sendReset();
    void sendQuit();

    // How often the solver goes over all joints and contacts within one physics
    // step, from the next physics step on. YARS ends with a message if the
    // number is not from 1 to 10000.
    void setSolverIterations(int iterations);
    int  getSolverIterations();

    // Where the robot shall go, drawn on the ground: the velocity along x and y in
    // m/s and where the front shall point, in degrees; and x and y of each point of
    // a path in m. Empty vectors take them away.
    void setTarget(const std::vector<double> &target);
    void setPath(const std::vector<double> &path);
    std::vector<double> getTarget();
    std::vector<double> getPath();

    void name(string *name);
    void configuration(string *configurationString);
    void data(string *dataString);

    int numberOfJoints();
    int numberOfSensors();

  private:
    void __sendMotorCommand();
    void __receiveSensorData();
    void __printData();
    void __configuration();
    void __readJointInformation();
    void __readSensorInformation();
    void __readRobotInformation();
    void __readDataTypeSpecs();
    void __readRobotName(string s);

    void __setName(string s, string *name);
    void __setDomain(string s, std::vector<Domain> *d);
    void __setDimension(string s, Entity *e);

    NamedPipe _namedPipe;

    int _sizeOfInt;
    int _sizeOfDouble;
    bool _end;
    bool _reset;

    std::vector<Sensor> _sensors;
    std::vector<Joint>  _joints;
    string              _name;

};

#endif // __YARS_CLIENT_COM_H__
