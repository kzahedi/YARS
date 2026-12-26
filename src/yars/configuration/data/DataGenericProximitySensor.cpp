#include <yars/configuration/data/DataGenericProximitySensor.h>
#include <yars/configuration/data/ViewCopy.h>
#include <yars/configuration/data/DataBinding.h>
#include <yars/configuration/data/DataPoseFactory.h>
#include <yars/configuration/data/DataDomainFactory.h>
#include <yars/util/noise/NoiseFactory.h>

#include <yars/defines/mutex.h>

# define YARS_STRING_DISTANCE                  (char*)"distance"
# define YARS_STRING_OPENING_ANGLES            (char*)"openingAngles"
# define YARS_STRING_MAPPING                   (char*)"mapping"
# define YARS_STRING_POSE                      (char*)"pose"
# define YARS_STRING_NAME                      (char*)"name"
# define YARS_STRING_OBJECT                    (char*)"object"
# define YARS_STRING_POSE_DEFINITION           (char*)"pose_definition"
# define YARS_STRING_MIN_MAX_DEFINITION        (char*)"min_max_definition"
# define YARS_STRING_XY_DEFINITION             (char*)"xy_definition"
# define YARS_STRING_NAME_DEFINITION           (char*)"name_definition"
# define YARS_STRING_RAD_DEG_DEFINITION        (char*)"radOrDeg_definition"
# define YARS_STRING_RAD                       (char*)"rad"
# define YARS_STRING_DEG                       (char*)"deg"
# define YARS_STRING_METER                     (char*)"meter"
# define YARS_STRING_METER_DEFINITION          (char*)"meter_definition"
# define YARS_STRING_OPENING_ANGLES_DEFINTION  (char*)"openingAngles_definition"
# define YARS_STRING_POSITIVE_NON_ZERO_DECIMAL (char*)"positive_non_zero_decimal_definition"


# define CONVERT_TO_RAD(x) x = x / 180.0 * M_PI
# define CONVERT_TO_DEG(x) x = x / M_PI  * 180.0

namespace
{
// Attribute binding table for the proximity sensor's own opening tag.
// Child-element dispatch stays hand-written below.
const std::vector<yars::AttributeBinding> &genericProximitySensorAttributeBindings()
{
  static const std::vector<yars::AttributeBinding> bindings = {
      {YARS_STRING_NAME,
       [](DataNode *self, const std::string &value)
       { static_cast<DataGenericProximitySensor *>(self)->setName(value); },
       /*required=*/false, /*defaultValue=*/nullptr},
  };
  return bindings;
}
} // namespace

DataGenericProximitySensor::DataGenericProximitySensor(DataNode *parent)
  : DataSensor(parent, DATA_GENERIC_PROXIMITY_SENSOR)
{
  _noise  = std::make_unique<DataNoise>(this);
  _n = NULL;
  _measuredDistance = 0;
  YM_INIT;
}

DataGenericProximitySensor::~DataGenericProximitySensor()
{
  YM_CLOSE;
  delete _n;
}

void DataGenericProximitySensor::add(DataParseElement *element)
{
  if(element->closing(YARS_STRING_GENERIC_PROXIMITY))
  {
    __setMapping();
    current = parent;
  }
  if(element->opening(YARS_STRING_GENERIC_PROXIMITY))
  {
    yars::applyAttributes(this, element, genericProximitySensorAttributeBindings());
  }
  if(element->opening(YARS_STRING_OBJECT))
  {
    element->set(YARS_STRING_NAME, _object);
  }
  if(element->opening(YARS_STRING_POSE))
  {
    DataPoseFactory::set(_pose, element);
  }
  if(element->opening(YARS_STRING_DISTANCE))
  {
    element->set(YARS_STRING_METER, _distance);
    _measuredDistance = _distance;
  }
  if(element->opening(YARS_STRING_MAPPING))
  {
    DataDomainFactory::set(_mapping, element);
  }
  if(element->opening(YARS_STRING_OPENING_ANGLES))
  {
    element->set(YARS_STRING_X, _openingAngles.x);
    element->set(YARS_STRING_Y, _openingAngles.y);
    CONVERT_TO_RAD(_openingAngles.x);
    CONVERT_TO_RAD(_openingAngles.y);
    if(element->attribute(YARS_STRING_TYPE) != NULL)
    {
      if(element->requiredAttribute(YARS_STRING_TYPE)->value() == YARS_STRING_RAD)
      {
        CONVERT_TO_DEG(_openingAngles.x);
        CONVERT_TO_DEG(_openingAngles.y);
      }
    }
  }
  if(element->opening(YARS_STRING_NOISE))
  {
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

Pose DataGenericProximitySensor::pose()
{
  YM_LOCK;
  Pose r = _pose;
  YM_UNLOCK;
  return r;
}

double DataGenericProximitySensor::distance()
{
  YM_LOCK;
  double r = _distance;
  YM_UNLOCK;
  return r;
}

P2D DataGenericProximitySensor::openingAngles()
{
  YM_LOCK;
  P2D r = _openingAngles;
  YM_UNLOCK;
  return r;
}

DataGenericProximitySensor* DataGenericProximitySensor::_copy()
{
  DataGenericProximitySensor *copy = new DataGenericProximitySensor(NULL);
  copy->_name             = _name;
  copy->_object           = _object;
  copy->_pose             = _pose;
  copy->_distance         = _distance;
  copy->_mapping          = _mapping;
  copy->_openingAngles    = _openingAngles;
  copy->_measuredDistance = _measuredDistance;
  if (_noise) copy->_noise.reset(_noise->copy());
  if (_filter != NULL) copy->_filter = _filter->copy();
  copy->__setMapping();
  return copy;
}

void DataGenericProximitySensor::setMeasuredDistance(double dist)
{
  YM_LOCK;
  _measuredDistance = MIN(_distance, dist);
  YM_UNLOCK;
}

void DataGenericProximitySensor::keepForView()
{
  YM_LOCK;
  _viewMeasuredDistance = _measuredDistance;
  YM_UNLOCK;
}

double DataGenericProximitySensor::getMeasuredDistance()
{
  if(ViewCopy::inUse()) return _viewMeasuredDistance;
  YM_LOCK;
  double r = _measuredDistance;
  YM_UNLOCK;
  return r;
}

double DataGenericProximitySensor::internalValue(int index)
{
  YM_LOCK;
  double r = _internalValue;
  YM_UNLOCK;
  return r;
}

double DataGenericProximitySensor::externalValue(int index)
{
  YM_LOCK;
  double r = _externalValue;
  YM_UNLOCK;
  return r;
}

void DataGenericProximitySensor::setInternalValue(int index, double v)
{
  YM_LOCK;
  _internalValue = _internalDomain.cut(v);
  _externalValue = _externalDomain.cut(_n->calculate(_internalExternalMapping.map(_internalValue)));
  YM_UNLOCK;
}

void DataGenericProximitySensor::setExternalValue(int index, double v)
{
  YM_LOCK;
  _externalValue = _externalDomain.cut(v);
  _internalValue = _internalExternalMapping.invMap(_externalValue);
  YM_UNLOCK;
}

void DataGenericProximitySensor::__setMapping()
{
  if(_n != NULL) delete _n;
  _externalDomain     = _mapping;
  _internalDomain.min = 0; _internalDomain.max = _distance;
  _internalExternalMapping.setInputDomain(_internalDomain);
  _internalExternalMapping.setOutputDomain(_externalDomain);
  _n = NoiseFactory::create(_noise.get());
}

Domain DataGenericProximitySensor::getInternalDomain(int index)
{
  YM_LOCK;
  Domain d = _internalDomain;
  YM_UNLOCK;
  return d;
}

Domain DataGenericProximitySensor::getExternalDomain(int index)
{
  YM_LOCK;
  Domain d = _externalDomain;
  YM_UNLOCK;
  return d;
}

void DataGenericProximitySensor::_resetTo(const DataSensor *sensor)
{
  DataGenericProximitySensor *other = (DataGenericProximitySensor*)sensor;
  _name          = other->name();
  _object        = other->object();
  _pose          = other->pose();
  _distance      = other->distance();
  _mapping       = other->mapping();
  _openingAngles = other->openingAngles();
  // deep copy: aliasing another sensor's noise would double-free
  _noise.reset(other->noise() ? other->noise()->copy() : nullptr);
  delete _filter;
  _filter = other->filter() ? other->filter()->copy() : nullptr;
  _measuredDistance = other->getMeasuredDistance();
  __setMapping();
}
