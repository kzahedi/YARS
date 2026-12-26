#include <yars/configuration/data/DataGenericVelocitySensor.h>
#include <yars/configuration/data/DataBinding.h>

#include <yars/configuration/data/DataDomainFactory.h>

#include <yars/util/noise/NoiseFactory.h>
#include <yars/defines/mutex.h>


# define YARS_STRING_MAPPING            (char*)"mapping"
# define YARS_STRING_POSE               (char*)"pose"
# define YARS_STRING_NAME               (char*)"name"
# define YARS_STRING_OBJECT             (char*)"object"
# define YARS_STRING_DOMAIN             (char*)"domain"
# define YARS_STRING_MIN_MAX_DEFINITION (char*)"min_max_definition"
# define YARS_STRING_NAME_DEFINITION    (char*)"name_definition"

namespace
{
// Attribute binding table for the velocity sensor's own opening tag.
// Child-element dispatch stays hand-written below.
const std::vector<yars::AttributeBinding> &genericVelocitySensorAttributeBindings()
{
  static const std::vector<yars::AttributeBinding> bindings = {
      {YARS_STRING_NAME,
       [](DataNode *self, const std::string &value)
       { static_cast<DataGenericVelocitySensor *>(self)->setName(value); },
       /*required=*/false, /*defaultValue=*/nullptr},
  };
  return bindings;
}
} // namespace

DataGenericVelocitySensor::DataGenericVelocitySensor(DataNode* parent)
  : DataSensor(parent, DATA_GENERIC_VELOCITY_SENSOR)
{
  YM_INIT;
}

DataGenericVelocitySensor::~DataGenericVelocitySensor()
{
  YM_CLOSE;
  delete _n;
}

void DataGenericVelocitySensor::add(DataParseElement *element)
{
  if(element->closing(YARS_STRING_GENERIC_VELOCITY_SENSOR))
  {
    __setMapping();
    current = parent;
  }
  if(element->opening(YARS_STRING_GENERIC_VELOCITY_SENSOR))
  {
    yars::applyAttributes(this, element, genericVelocitySensorAttributeBindings());
  }
  if(element->opening(YARS_STRING_OBJECT))
  {
    element->set(YARS_STRING_NAME, _object);
  }
  if(element->opening(YARS_STRING_MAPPING))
  {
    DataDomainFactory::set(_mapping, element);
  }
  if(element->opening(YARS_STRING_DOMAIN))
  {
    DataDomainFactory::set(_domain, element);
  }
  if(element->opening(YARS_STRING_NOISE))
  {
    _noise  = std::make_unique<DataNoise>(this);
    current = _noise.get();
    _noise->add(element);
  }
  if(element->opening(YARS_STRING_FILTER))
  {
    _filter = new DataFilter(this);
    current = _filter;
    _filter->add(element);
  }
}

Domain DataGenericVelocitySensor::domain()
{
  return _domain;
}

DataGenericVelocitySensor* DataGenericVelocitySensor::_copy()
{
  DataGenericVelocitySensor *copy = new DataGenericVelocitySensor(NULL);
  copy->_name = _name;
  copy->_object = _object;
  copy->_mapping = _mapping;
  copy->_domain = _domain;
  if (_filter != NULL) copy->_filter = _filter->copy();
  if (_noise) copy->_noise.reset(_noise->copy());
  copy->__setMapping();
  return copy;
}

double DataGenericVelocitySensor::internalValue(int index)
{
  YM_LOCK;
  double r = _internalValue;
  YM_UNLOCK;
  return r;
}

double DataGenericVelocitySensor::externalValue(int index)
{
  YM_LOCK;
  double r = _externalValue;
  YM_UNLOCK;
  return r;
}

void DataGenericVelocitySensor::setInternalValue(int index, double v)
{
  YM_LOCK;
  _internalValue = _internalDomain.cut(v);
  _externalValue = _externalDomain.cut(_n->calculate(_internalExternalMapping.map(_internalValue)));
  YM_UNLOCK;
}

void DataGenericVelocitySensor::setExternalValue(int index, double v)
{
  YM_LOCK;
  _externalValue = _externalDomain.cut(v);
  _internalValue = _internalExternalMapping.invMap(_externalValue);
  YM_UNLOCK;
}

void DataGenericVelocitySensor::__setMapping()
{
  _externalDomain = _mapping;
  _internalDomain = _domain;
  _internalExternalMapping.setInputDomain(_internalDomain);
  _internalExternalMapping.setOutputDomain(_externalDomain);
  _n = NoiseFactory::create(_noise.get());
}

Domain DataGenericVelocitySensor::getInternalDomain(int index)
{
  YM_LOCK;
  Domain d = _internalDomain;
  YM_UNLOCK;
  return d;
}

Domain DataGenericVelocitySensor::getExternalDomain(int index)
{
  YM_LOCK;
  Domain d = _externalDomain;
  YM_UNLOCK;
  return d;
}

void DataGenericVelocitySensor::_resetTo(const DataSensor *sensor)
{
  DataGenericVelocitySensor *other = (DataGenericVelocitySensor*)sensor;
  _name    = other->name();
  _object  = other->object();
  _mapping = other->mapping();
  _domain  = other->domain();
  delete _filter;
  _filter = other->filter() ? other->filter()->copy() : nullptr;
  // deep copy: aliasing another sensor's noise would double-free
  _noise.reset(other->noise() ? other->noise()->copy() : nullptr);
  __setMapping();
}
