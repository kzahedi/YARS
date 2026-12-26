#include "DataGenericSignalSensor.h"
#include "DataBinding.h"
#include "DataDomainFactory.h"

# define YARS_STRING_SOURCE             (char*)"source"
# define YARS_STRING_MAPPING            (char*)"mapping"
# define YARS_STRING_POSE               (char*)"pose"
# define YARS_STRING_NAME               (char*)"name"
# define YARS_STRING_OBJECT             (char*)"object"
# define YARS_STRING_MIN_MAX_DEFINITION (char*)"min_max_definition"
# define YARS_STRING_NAME_DEFINITION    (char*)"name_definition"

namespace
{
// Attribute binding table for the signal sensor's own opening tag.
// Child-element dispatch stays hand-written below.
const std::vector<yars::AttributeBinding> &genericSignalSensorAttributeBindings()
{
  static const std::vector<yars::AttributeBinding> bindings = {
      {YARS_STRING_NAME,
       [](DataNode *self, const std::string &value)
       { static_cast<DataGenericSignalSensor *>(self)->setName(value); },
       /*required=*/false, /*defaultValue=*/nullptr},
  };
  return bindings;
}
} // namespace

DataGenericSignalSensor::DataGenericSignalSensor(DataNode* parent)
  : DataSensor(parent, DATA_GENERIC_SIGNAL_SENSOR)
{
}

DataGenericSignalSensor::~DataGenericSignalSensor()
{
}

void DataGenericSignalSensor::add(DataParseElement *element)
{
  if(element->closing(YARS_STRING_GENERIC_SIGNAL_SENSOR))
  {
    current = parent;
  }
  if(element->opening(YARS_STRING_GENERIC_SIGNAL_SENSOR))
  {
    yars::applyAttributes(this, element, genericSignalSensorAttributeBindings());
  }
  if(element->opening(YARS_STRING_SOURCE))
  {
    element->set(YARS_STRING_NAME, _signal);
  }
  if(element->opening(YARS_STRING_MAPPING))
  {
    DataDomainFactory::set(_mapping, element);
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

string DataGenericSignalSensor::signal()
{
  return _signal;
}

DataGenericSignalSensor* DataGenericSignalSensor::_copy()
{
  DataGenericSignalSensor *copy = new DataGenericSignalSensor(NULL);
  copy->_name = _name;
  copy->_signal = _signal;
  copy->_mapping = _mapping;
  if (_filter != NULL) copy->_filter = _filter->copy();
  if (_noise) copy->_noise.reset(_noise->copy());
  return copy;
}

void DataGenericSignalSensor::_resetTo(const DataSensor *sensor)
{
  DataGenericSignalSensor *other = (DataGenericSignalSensor*)sensor;
  _name    = other->name();
  _signal  = other->signal();
  _mapping = other->mapping();
  delete _filter;
  _filter = other->filter() ? other->filter()->copy() : nullptr;
  // deep copy: aliasing another sensor's noise would double-free
  _noise.reset(other->noise() ? other->noise()->copy() : nullptr);
}
