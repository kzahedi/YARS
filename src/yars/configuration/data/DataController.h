#ifndef __DATA_CONTROLLER_H__
#define __DATA_CONTROLLER_H__

# define YARS_STRING_CONTROLLER            (char*)"controller"
# define YARS_STRING_CONTROLLER_DEFINITION (char*)"controller_definition"

#include <yars/configuration/data/DataNode.h>
#include <yars/configuration/data/DataParameter.h>
#include <yars/configuration/data/DataActuator.h>
#include <yars/types/Matrix.h>

#include <map>
#include <vector>
#include <string>

using namespace std;

class DataController : public DataNode, public std::vector<DataParameter*>
{
  public:
    DataController(DataNode *parent);
    virtual ~DataController() { };

    void add(DataParseElement *element);

    string module();
    string name();
    string moduleName(); // as written in the config, name() is the found file
    void setModule(string module);
    DataController* copy();

    void addLoggable(string name, double              *value);
    void addLoggable(string name, int                *value);
    void addLoggable(string name, std::vector<double> *vector);
    void addLoggable(string name, ::Matrix           *matrix);

    bool getLoggable(string name, double              &real);
    bool getLoggable(string name, int                &real);
    bool getLoggable(string name, std::vector<double> &vector);
    bool getLoggable(string name, ::Matrix           &matrix);

    void resetTo(const DataController *other);

    void clearOsd();
    std::vector<string>::const_iterator s_begin();
    std::vector<string>::const_iterator s_end();
    void addLine(string s);

    void addActuator(DataActuator *actuator);
    DataActuator* actuator(string name);

    void lockOSD();
    void unlockOSD();

    int frequency();
    void applySimulatorFrequency(int simFreq, int defaultFrequency, string robot);

  protected:
    string                            _module;
    string                            _name;

    map<string, double*>               _reals;
    map<string, int*>                 _ints;
    map<string, ::Matrix*>            _matrices;
    map<string, std::vector<double>* > _vectors;

    std::vector<string>               _osd;
    std::vector<DataActuator*>        _actuators;
    pthread_mutex_t                   _osdMutex;
    int                               _frequency;
    // At the end: controllers built before it was added still find the others
    string                            _moduleName;
};

#endif // __DATA_CONTROLLER_H__
