#include <yars/configuration/data/DataLoggingObject.h>
#include "DataBinding.h"

#include <yars/util/YarsErrorHandler.h>

#include <cstdlib>
#include <sstream>

using namespace std;

# define YARS_STRING_TARGET                    (char*)"target"
# define YARS_STRING_USE                       (char*)"use"
# define YARS_STRING_OBJECT_VALUE_DEFINITION   (char*)"value_definition"
# define YARS_STRING_OBJECT_USE_DEFINITION     (char*)"object_use_definition"
# define YARS_STRING_PRECISION                 (char*)"precision"
# define YARS_STRING_POSITIVE_NON_ZERO_INTEGER (char*)"positive_non_zero_integer_definition"

# define YARS_STRING_X                         "x"
# define YARS_STRING_Y                         "y"
# define YARS_STRING_Z                         "z"
# define YARS_STRING_ALPHA                     "alpha"
# define YARS_STRING_BETA                      "beta"
# define YARS_STRING_GAMMA                     "gamma"

namespace
{
// Attribute binding table for the object logger's own opening tag.
// Child-element dispatch (use) stays hand-written below.
const std::vector<yars::AttributeBinding> &loggingObjectAttributeBindings()
{
  static const std::vector<yars::AttributeBinding> bindings = {
      {YARS_STRING_TARGET,
       [](DataNode *self, const std::string &value)
       { static_cast<DataLoggingObject *>(self)->setTarget(value); },
       /*required=*/false, /*defaultValue=*/nullptr},
      {YARS_STRING_PRECISION,
       [](DataNode *self, const std::string &value)
       { static_cast<DataLoggingObject *>(self)->setPrecision(atoi(value.c_str())); },
       /*required=*/false, /*defaultValue=*/nullptr},
  };
  return bindings;
}
} // namespace

DataLoggingObject::DataLoggingObject(DataNode *parent)
  : DataNode(parent)
{
  _object = NULL;
  _precision = -1;
}

DataLoggingObject::~DataLoggingObject()
{
  // _object belongs to the robot or the environment
  clear();
}

void DataLoggingObject::add(DataParseElement *element)
{
  if(element->closing(YARS_STRING_LOGGING_OBJECT))
  {
    current = parent;
  }
  if(element->opening(YARS_STRING_LOGGING_OBJECT))
  {
    yars::applyAttributes(this, element, loggingObjectAttributeBindings());
  }
  if(element->opening(YARS_STRING_USE))
  {
    string v;
    element->set(YARS_STRING_VALUE, v);
    push_back(v);
  }
}

DataLoggingObject* DataLoggingObject::copy()
{
  DataLoggingObject *copy = new DataLoggingObject(NULL);
  copy->_target = _target;
  copy->_precision = _precision;
  for(std::vector<string>::iterator v = begin(); v != end(); v++)
  {
    copy->push_back(*v);
  }
  return copy;
}

string DataLoggingObject::target()
{
  return _target;
}

void DataLoggingObject::setTarget(string target)
{
  _target = target;
}

void DataLoggingObject::setPrecision(int precision)
{
  _precision = precision;
}

DataObject* DataLoggingObject::object()
{
  return _object;
}

void DataLoggingObject::set(DataObject* object)
{
  _object = object;
}

int DataLoggingObject::precision()
{
  return _precision;
}
