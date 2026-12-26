#include <yars/configuration/data/DataGenericActuatorSensor.h>
#include <yars/configuration/data/DataBinding.h>

#include <yars/configuration/data/DataDomainFactory.h>

#include <yars/util/noise/NoiseFactory.h>
#include <yars/defines/mutex.h>

# define YARS_STRING_MAPPING            (char*)"mapping"
# define YARS_STRING_POSE               (char*)"pose"
# define YARS_STRING_NAME               (char*)"name"
# define YARS_STRING_OBJECT             (char*)"object"
# define YARS_STRING_TYPE               (char*)"type"
# define YARS_STRING_TYPE_DEFINITION    (char*)"type_definition"
# define YARS_STRING_DOMAIN             (char*)"domain"
# define YARS_STRING_MIN_MAX_DEFINITION (char*)"min_max_definition"
# define YARS_STRING_NAME_DEFINITION    (char*)"name_definition"

# define YARS_STRING_X                  (char*)"x"
# define YARS_STRING_Y                  (char*)"y"
# define YARS_STRING_Z                  (char*)"z"

# define YARS_STRING_AXIS_DEFINITION    (char*)"generic_actuator_sensor_axis_definition"
# define YARS_STRING_DEFLECTION         (char*)"deflection"
# define YARS_STRING_VELOCITY           (char*)"velocity"
# define YARS_STRING_DOMAIN_DEFINITION  (char*)"generic_actuator_domain_definition"
# define YARS_STRING_ANGULAR            (char*)"angular"
# define YARS_STRING_LINEAR             (char*)"linear"

namespace
{
// Attribute binding table for the actuator sensor's own opening tag.
// Child-element dispatch stays hand-written below.
const std::vector<yars::AttributeBinding> &genericActuatorSensorAttributeBindings()
{
  static const std::vector<yars::AttributeBinding> bindings = {
      {YARS_STRING_NAME,
       [](DataNode *self, const std::string &value)
       { static_cast<DataGenericActuatorSensor *>(self)->setName(value); },
       /*required=*/false, /*defaultValue=*/nullptr},
  };
  return bindings;
}
} // namespace

DataGenericActuatorSensor::DataGenericActuatorSensor(DataNode* parent)
  : DataSensor(parent, DATA_GENERIC_ACTUATOR_SENSOR)
{
  _dimension       = 0;
  _processingXAxis = false;
  _processingYAxis = false;
  _processingZAxis = false;

  YM_INIT;
}

DataGenericActuatorSensor::~DataGenericActuatorSensor()
{
  YM_CLOSE;
}

void DataGenericActuatorSensor::add(DataParseElement *element)
{
  if(element->closing(YARS_STRING_GENERIC_ACTUATOR_SENSOR))
  {
    _internalValue.resize(_dimension);
    _externalValue.resize(_dimension);
    __setMapping();

    current = parent;
  }
  if(element->opening(YARS_STRING_GENERIC_ACTUATOR_SENSOR))
  {
    yars::applyAttributes(this, element, genericActuatorSensorAttributeBindings());
  }
  if(element->opening(YARS_STRING_OBJECT))
  {
    element->set(YARS_STRING_NAME, _object);
  }

  if(element->opening(YARS_STRING_DEFLECTION))
  {
    if(_currentType == YARS_STRING_ANGULAR)
    {
      if(_processingXAxis)
      {
        _types.push_back(GENERIC_ACTUATOR_SENSOR_X_DEFLECTION_ANGULAR);
        _logName.push_back(_name + " (x angular deflection)");
      }
      if(_processingYAxis)
      {
        _types.push_back(GENERIC_ACTUATOR_SENSOR_Y_DEFLECTION_ANGULAR);
        _logName.push_back(_name + " (y angular deflection)");
      }
      if(_processingZAxis)
      {
        _types.push_back(GENERIC_ACTUATOR_SENSOR_Z_DEFLECTION_ANGULAR);
        _logName.push_back(_name + " (z angular deflection)");
      }
    }
    else
    {
      if(_processingXAxis)
      {
        _types.push_back(GENERIC_ACTUATOR_SENSOR_X_DEFLECTION_LINEAR);
        _logName.push_back(_name + " (x linear deflection)");
      }
      if(_processingYAxis)
      {
        _types.push_back(GENERIC_ACTUATOR_SENSOR_Y_DEFLECTION_LINEAR);
        _logName.push_back(_name + " (y linear deflection)");
      }
      if(_processingZAxis)
      {
        _types.push_back(GENERIC_ACTUATOR_SENSOR_Z_DEFLECTION_LINEAR);
        _logName.push_back(_name + " (z linear deflection)");
      }
    }
    _dimension = _types.size();
  }

  if(element->opening(YARS_STRING_VELOCITY))
  {
    if(_currentType == string(YARS_STRING_ANGULAR))
    {
      if(_processingXAxis)
      {
        _types.push_back(GENERIC_ACTUATOR_SENSOR_X_VELOCITY_ANGULAR);
        _logName.push_back(_name + " (x angular velocity)");
      }
      if(_processingYAxis)
      {
        _types.push_back(GENERIC_ACTUATOR_SENSOR_Y_VELOCITY_ANGULAR);
        _logName.push_back(_name + " (y angular velocity)");
      }
      if(_processingZAxis)
      {
        _types.push_back(GENERIC_ACTUATOR_SENSOR_Z_VELOCITY_ANGULAR);
        _logName.push_back(_name + " (z angular velocity)");
      }
    }
    else
    {
      if(_processingXAxis)
      {
        _types.push_back(GENERIC_ACTUATOR_SENSOR_X_VELOCITY_LINEAR);
        _logName.push_back(_name + " (x linear velocity)");
      }
      if(_processingYAxis)
      {
        _types.push_back(GENERIC_ACTUATOR_SENSOR_Y_VELOCITY_LINEAR);
        _logName.push_back(_name + " (y linear velocity)");
      }
      if(_processingZAxis)
      {
        _types.push_back(GENERIC_ACTUATOR_SENSOR_Z_VELOCITY_LINEAR);
        _logName.push_back(_name + " (z linear velocity)");
      }
    }
    _dimension = _types.size();
  }

  if(element->opening(YARS_STRING_MAPPING))
  {
    Domain m;
    DataDomainFactory::set(m, element);
    _mapping.push_back(m);
  }
  if(element->opening(YARS_STRING_DOMAIN))
  {
    Domain d;
    DataDomainFactory::set(d, element);
    _domain.push_back(d);
  }
  if(element->opening(YARS_STRING_NOISE))
  {
    DataNoise *noise  = new DataNoise(this);
    current = noise;
    noise->add(element);
    _noise.push_back(noise);
  }
  if(element->opening(YARS_STRING_FILTER))
  {
    DataFilter *filter = new DataFilter(this);
    current = filter;
    filter->add(element);
    _filter.push_back(filter);
  }

  if(element->closing(YARS_STRING_X) ||
     element->closing(YARS_STRING_Y) ||
     element->closing(YARS_STRING_Z))
  {
    _processingXAxis = false;
    _processingYAxis = false;
    _processingZAxis = false;
    _currentType     = "";
  }

  if(element->opening(YARS_STRING_X) ||
     element->opening(YARS_STRING_Y) ||
     element->opening(YARS_STRING_Z))
  {
    element->set(YARS_STRING_TYPE, _currentType);
  }

  if(element->opening(YARS_STRING_X)) _processingXAxis = true;
  if(element->opening(YARS_STRING_Y)) _processingYAxis = true;
  if(element->opening(YARS_STRING_Z)) _processingZAxis = true;

}

Domain DataGenericActuatorSensor::domain(int index)
{
  YM_LOCK;
  Domain d = _domain[index];
  YM_UNLOCK;
  return d;
}

DataGenericActuatorSensor* DataGenericActuatorSensor::_copy()
{
  DataGenericActuatorSensor *copy = new DataGenericActuatorSensor(NULL);
  copy->_name      = _name;
  copy->_object    = _object;
  copy->_dimension = _dimension;
  for(int i = 0; i < _types.size();   i++) copy->_types.push_back(_types[i]);
  for(int i = 0; i < _mapping.size(); i++) copy->_mapping.push_back(_mapping[i]);
  for(int i = 0; i < _domain.size();  i++) copy->_domain.push_back(_domain[i]);
  for(int i = 0; i < _filter.size();  i++) copy->_filter.push_back(_filter[i]->copy());
  for(int i = 0; i < _noise.size();   i++) copy->_noise.push_back(_noise[i]->copy());
  for(int i = 0; i < _logName.size(); i++) copy->_logName.push_back(_logName[i]);
  copy->_internalValue.resize(_dimension);
  copy->_externalValue.resize(_dimension);
  copy->__setMapping();
  return copy;
}

double DataGenericActuatorSensor::internalValue(int index)
{
  YM_LOCK;
  double r = _internalValue[index];
  YM_UNLOCK;
  return r;
}

double DataGenericActuatorSensor::externalValue(int index)
{
  YM_LOCK;
  double r = _externalValue[index];
  YM_UNLOCK;
  return r;
}

void DataGenericActuatorSensor::setInternalValue(int index, double v)
{
  YM_LOCK;
  // cout << "internal domain " << index << " = " << _internalDomain[index] << endl;
  _internalValue[index] = _internalDomain[index].cut(v);
  _externalValue[index] = _externalDomain[index].cut(_n[index]->calculate(_internalExternalMapping[index].map(_internalValue[index])));
  YM_UNLOCK;
}

void DataGenericActuatorSensor::setExternalValue(int index, double v)
{
  YM_LOCK;
  _externalValue[index] = _externalDomain[index].cut(v);
  _internalValue[index] = _internalExternalMapping[index].invMap(_externalValue[index]);
  YM_UNLOCK;
}

void DataGenericActuatorSensor::__setMapping()
{
  // An axis may lack its mapping or its domain
  _mapping.resize(_dimension);
  _domain.resize(_dimension);
  _externalDomain.clear();
  _internalDomain.clear();
  _internalExternalMapping.clear();
  _internalExternalMapping.clear();
  _n.clear();
  _externalDomain.resize(_dimension);
  _internalDomain.resize(_dimension);
  _internalExternalMapping.resize(_dimension);
  _internalExternalMapping.resize(_dimension);
  _n.resize(_dimension);
  for(int i = 0; i < _dimension; i++)
  {
    _externalDomain[i] = _mapping[i];
    _internalDomain[i] = _domain[i];
    // cout << "for actuator " << i << " domain " << _domain[i] << endl;
    _internalExternalMapping[i].setInputDomain(_internalDomain[i]);
    _internalExternalMapping[i].setOutputDomain(_externalDomain[i]);
    if(i < _noise.size()) _n[i] = NoiseFactory::create(_noise[i]);
    else                  _n[i] = NoiseFactory::create(NULL);
  }

  for(int i = 0; i < _dimension; i++)
    if(_types[i] & (GENERIC_ACTUATOR_SENSOR_ANGULAR | GENERIC_ACTUATOR_SENSOR_DEFLECTION))
      __setDegToRad(i);

}

void DataGenericActuatorSensor::setInternalDomain(int index, Domain d)
{
  YM_LOCK;
  _internalDomain[index] = d;
  __setMapping();
  YM_UNLOCK;
}

void DataGenericActuatorSensor::setExternalDomain(int index, Domain d)
{
  YM_LOCK;
  _externalDomain[index] = d;
  __setMapping();
  YM_UNLOCK;
}

Domain DataGenericActuatorSensor::getInternalDomain(int index)
{
  YM_LOCK;
  Domain d = _internalDomain[index];
  YM_UNLOCK;
  return d;
}

Domain DataGenericActuatorSensor::getExternalDomain(int index)
{
  YM_LOCK;
  Domain d = _externalDomain[index];
  YM_UNLOCK;
  return d;
}

void DataGenericActuatorSensor::_resetTo(const DataSensor *sensor)
{
  DataGenericActuatorSensor *other = (DataGenericActuatorSensor*)sensor;
  _name    = other->name();
  _object  = other->object();
  _dimension = other->_dimension;
  _types   = other->_types;
  _mapping = other->_mapping;
  _domain  = other->_domain;
  // Deep copies, because each sensor deletes its own
  for(DataFilter *f : _filter) delete f;
  for(DataNoise  *n : _noise)  delete n;
  _filter.clear();
  _noise.clear();
  for(DataFilter *f : other->_filter) _filter.push_back(f->copy());
  for(DataNoise  *n : other->_noise)  _noise.push_back(n->copy());
  __setMapping();
}

void DataGenericActuatorSensor::__setDegToRad(int index)
{
  _internalDomain[index] *= M_PI/180.0;
  _internalExternalMapping[index].setInputDomain(_internalDomain[index]);
}

int DataGenericActuatorSensor::dimension()
{
  return _dimension;
}

int DataGenericActuatorSensor::type(int index)
{
  return _types[index];
}

string DataGenericActuatorSensor::logName(int index)
{
  return _logName[index];
}
