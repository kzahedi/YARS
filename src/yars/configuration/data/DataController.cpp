#include <yars/configuration/data/DataController.h>
#include <yars/configuration/data/DataActuators.h>

#include <yars/util/Directories.h>
#include <yars/util/YarsErrorHandler.h>

#include <sstream>

# define YARS_STRING_MODULE                    (char*)"module"
# define YARS_STRING_NAME                      (char*)"name"
# define YARS_STRING_FREQUENCY                 (char*)"frequency"
# define YARS_STRING_POSITIVE_NON_ZERO_INTEGER (char*)"positive_non_zero_integer_definition"

DataController::DataController(DataNode *parent)
  : DataNode(parent)
{
  pthread_mutexattr_t pthread_mutexattr_default;
  pthread_mutexattr_init(&pthread_mutexattr_default);
  pthread_mutex_init(&_osdMutex, &pthread_mutexattr_default);

  _frequency = 0;
}

void DataController::applySimulatorFrequency(int simFreq, int defaultFrequency, string robot)
{
  // JsonCheck says so when the default is used
  if(_frequency <= 0) _frequency = defaultFrequency;

  if(simFreq % _frequency != 0)
  {
    int below = _frequency;
    while(simFreq % below != 0) below--;
    int above = _frequency;
    while(above < simFreq && simFreq % above != 0) above++;

    stringstream oss;
    oss << "Robot \"" << robot << "\": controller.frequency is " << _frequency
        << ", but simulator.frequency (" << simFreq << ") must be a multiple of it, for example ";
    if(above > simFreq) oss << below;
    else                oss << below << " or " << above;
    YarsErrorHandler::push(oss.str());
  }
  _frequency = simFreq / _frequency;
}

void DataController::add(DataParseElement *element)
{
  if(element->closing(YARS_STRING_CONTROLLER))
  {
    string n = _name;
    Directories directories;
    if(!directories.getController(&n, _name))
    {
      YarsErrorHandler::push("Controller '%s' not found (controller.module, looked for in ., ./lib, "
                             "~/.yars/lib, /usr/local/lib and the folder given with --lib)", _name.c_str());
    }
    _name   = n;

    current = parent;

  }
  if(element->opening(YARS_STRING_CONTROLLER))
  {
    element->set(YARS_STRING_MODULE,    _module);
    element->set(YARS_STRING_FREQUENCY, _frequency);
    _name       = _module;
    _moduleName = _module;
  }
  if(element->opening(YARS_STRING_PARAMETER))
  {
    DataParameter *parameter = new DataParameter(this);
    parameter->add(element);
    current = parameter;
    push_back(parameter);
  }
}

string DataController::module()
{
  return _module;
}

void DataController::setModule(string module)
{
  _module = module;
}

DataController* DataController::copy()
{
  DataController *copy = new DataController(NULL);
  copy->_module    = _module;
  copy->_name      = _name;
  copy->_moduleName = _moduleName;
  copy->_frequency = _frequency;
  for(std::vector<DataParameter*>::iterator i = begin(); i != end(); i++)
  {
    copy->push_back((*i)->copy());
  }
  return copy;
}

void DataController::addLoggable(string name, double *value)
{
  _reals.insert(std::make_pair(name, value));
}

void DataController::addLoggable(string name, int *value)
{
  _ints.insert(std::make_pair(name, value));
}

void DataController::addLoggable(string name, ::Matrix *value)
{
  _matrices.insert(std::make_pair(name, value));
}

void DataController::addLoggable(string name, std::vector<double> *vector)
{
  _vectors.insert(std::make_pair(name, vector));
}


bool DataController::getLoggable(string name, double &real)
{
  for (const auto &[key, ptr] : _reals)
  {
    if (key == name)
    {
      real = *ptr;
      return true;
    }
  }
  return false;
}

bool DataController::getLoggable(string name, int &integer)
{
  for (const auto &[key, ptr] : _ints)
  {
    if (key == name)
    {
      integer = *ptr;
      return true;
    }
  }
  return false;
}

bool DataController::getLoggable(string name, ::Matrix &matrix)
{
  for (const auto &[key, ptr] : _matrices)
  {
    if (key == name)
    {
      matrix = *ptr;
      return true;
    }
  }
  return false;
}

bool DataController::getLoggable(string name, std::vector<double> &vec)
{
  for (const auto &[key, ptr] : _vectors)
  {
    if (key == name)
    {
      vec = *ptr;
      return true;
    }
  }
  return false;
}

string DataController::name()
{
  return _name;
}

string DataController::moduleName()
{
  return _moduleName;
}


void DataController::resetTo(const DataController *other)
{
  for(int i = 0; i < (int)size(); i++)
  {
    at(i)->resetTo((*other)[i]);
  }
}

void DataController::clearOsd()
{
  _osd.clear();
}

std::vector<string>::const_iterator DataController::s_begin()
{
  return _osd.begin();
}

std::vector<string>::const_iterator DataController::s_end()
{
  return _osd.end();
}

void DataController::addLine(string s)
{
  if(_osd.size() > 0) _osd.push_back("\n");
  _osd.push_back(s);
}

DataActuator* DataController::actuator(string name)
{
  for (auto *a : _actuators)
  {
    if (a->name() == name) return a;
  }
  return nullptr;
}

void DataController::addActuator(DataActuator *actuator)
{
  _actuators.push_back(actuator);
}

void DataController::lockOSD()
{
  pthread_mutex_lock(&_osdMutex);
}

void DataController::unlockOSD()
{
  pthread_mutex_unlock(&_osdMutex);
}

int DataController::frequency()
{
  return _frequency;
}
