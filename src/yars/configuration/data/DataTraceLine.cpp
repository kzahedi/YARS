#include <yars/configuration/data/DataTraceLine.h>
#include <yars/configuration/data/ViewCopy.h>
#include <yars/configuration/data/DataColourFactory.h>
#include <yars/configuration/data/DataPositionFactory.h>

#include <yars/configuration/YarsConfiguration.h>

# define YARS_STRING_TARGET                        (char*)"target"
# define YARS_STRING_COLOR                         (char*)"colour"
# define YARS_STRING_OFFSET                        (char*)"offset"
# define YARS_STRING_OFFSET_DEFINITION             (char*)"offset_definition"
# define YARS_STRING_INIT                          (char*)"init"
# define YARS_STRING_INIT_DEFINITION               (char*)"init_traceline_definition"
# define YARS_STRING_FINAL                         (char*)"final"
# define YARS_STRING_FINAL_DEFINITION              (char*)"final_traceline_definition"
# define YARS_STRING_X                             (char*)"x"
# define YARS_STRING_Y                             (char*)"y"
# define YARS_STRING_Z                             (char*)"z"
# define YARS_STRING_SIZE                          (char*)"size"
# define YARS_STRING_COLOR_HEX_DEFINITION          (char*)"colour_hex_definition"
# define YARS_STRING_LENGTH                        (char*)"length"
# define YARS_STRING_NR_OF_ELEMENTS                (char*)"max"
# define YARS_STRING_LOCAL                         (char*)"local"
# define YARS_STRING_COLOR_HEX_REG_EXP_DEFINITION  (char*)"colour_hex_rgba_definition"
# define YARS_STRING_XSD_HEX_COLOR                 (char*)"[A-Fa-f0-9]{6}([A-Fa-f0-9]{2}){0,1}"
# define YARS_STRING_TRUE_FALSE_DEFINITION         (char*)"true_false_definition"
# define YARS_STRING_POSITIVE_NON_ZERO_INTEGER     (char*)"positive_non_zero_integer_definition"
# define YARS_STRING_NAME                          (char*)"name"
# define YARS_STRING_LINE                          (char*)"line"
# define YARS_STRING_TIME                          (char*)"time"
# define YARS_STRING_PARTICLES                     (char*)"particles"
# define YARS_STRING_BILLBOARD                     (char*)"billboard"
# define YARS_STRING_TEXTURE                       (char*)"texture"

# define YARS_STRING_PROJECT                       (char*)"project"
# define YARS_STRING_PROJECT_XY                    (char*)"xy"
# define YARS_STRING_PROJECT_XZ                    (char*)"xz"
# define YARS_STRING_PROJECT_YZ                    (char*)"yz"

# define YARS_STRING_PLANES_DEFINITION             (char*)"planes_definition"

std::atomic<int> DataTraceLine::resets{0};
int DataTraceLine::presentResets = 0;

DataTraceLine::DataTraceLine(DataNode *parent)
  : DataNode(parent)
{
  _lineWidth       = 0.1;
  _finalWidth      = 0.0;
  _max             = 1;
  _length          = 10;
  _local           = true; // coordinates in local coordinate system
  _texture         = "YARS/TraceLine";
  _particles       = "YARS/TraceParticles";
  _billboard       = "YARS/FlyingLightMaterial";
  _useParticles    = true;
  _useLine         = true;
  _useBillboard    = true;
  _time            = 1.0;
  _nrOfElements    = 100;
  _project         = false;
  _projectionPlane = -1;
  set_capacity(1);
}

void DataTraceLine::add(DataParseElement *element)
{
  if(element->closing(YARS_STRING_TRACE))
  {
    current = parent;
  }

  if(element->opening(YARS_STRING_TRACE))
  {
    element->set(YARS_STRING_TARGET,         _target);
    element->set(YARS_STRING_LENGTH,         _length);
    element->set(YARS_STRING_NR_OF_ELEMENTS, _nrOfElements);
    element->set(YARS_STRING_TIME,           _time);
    element->set(YARS_STRING_PARTICLES,      _useParticles);
    element->set(YARS_STRING_LINE,           _useLine);
    element->set(YARS_STRING_BILLBOARD,      _useBillboard);
    if(element->hasAttriute(YARS_STRING_PROJECT))
    {
      string s;
      element->set(YARS_STRING_PROJECT, s);
      if(s == YARS_STRING_PROJECT_XY) _projectionPlane = DATA_TRACE_PROJECT_XY;
      if(s == YARS_STRING_PROJECT_XZ) _projectionPlane = DATA_TRACE_PROJECT_XZ;
      if(s == YARS_STRING_PROJECT_YZ) _projectionPlane = DATA_TRACE_PROJECT_YZ;
      _project = true;
    }
  }


  if(element->opening(YARS_STRING_OFFSET))
  {
    element->set(YARS_STRING_LOCAL, _local);
    element->set(YARS_STRING_X,     _offset.x);
    element->set(YARS_STRING_Y,     _offset.y);
    element->set(YARS_STRING_Z,     _offset.z);
  }

  if(element->opening(YARS_STRING_TEXTURE))   _texture   = element->requiredAttribute(YARS_STRING_NAME)->value();
  if(element->opening(YARS_STRING_PARTICLES)) _particles = element->requiredAttribute(YARS_STRING_NAME)->value();
  if(element->opening(YARS_STRING_BILLBOARD)) _billboard = element->requiredAttribute(YARS_STRING_NAME)->value();

  if(element->opening(YARS_STRING_INIT))
  {
    element->set(YARS_STRING_SIZE,   _lineWidth);
    DataColourFactory::set(_color, element->requiredAttribute(YARS_STRING_COLOR)->value());
  }

  if(element->opening(YARS_STRING_FINAL))
  {
    element->set(YARS_STRING_SIZE, _finalWidth);
    DataColourFactory::set(_finalColour, element->requiredAttribute(YARS_STRING_COLOR)->value());
  }

}

string DataTraceLine::target()
{
  return _target;
}

double DataTraceLine::lineWidth()
{
  return _lineWidth;
}

DataTraceLine* DataTraceLine::copy()
{
  DataTraceLine *copy    = new DataTraceLine(NULL);
  copy->_target          = _target;
  copy->_lineWidth       = _lineWidth;
  copy->_finalWidth      = _finalWidth;
  copy->_length          = _length;
  copy->_time            = _time;
  copy->_texture         = _texture;
  copy->_particles       = _particles;
  copy->_billboard       = _billboard;
  copy->_finalColour     = _finalColour;
  copy->_position        = _position;
  copy->_useLine         = _useLine;
  copy->_useParticles    = _useParticles;
  copy->_useBillboard    = _useBillboard;
  copy->_color           = _color;
  copy->_offset          = _offset;
  copy->_project         = _project;
  copy->_projectionPlane = _projectionPlane;
  copy->_nrOfElements    = _nrOfElements;
  copy->set_capacity(1);
  return copy;
}

P3D DataTraceLine::position()
{
  if(ViewCopy::inUse()) return _viewPosition;
  return back();
}

DataTraceLine::size_type DataTraceLine::size() const
{
  if(ViewCopy::inUse()) return 1;
  return DataTrace::size();
}

void DataTraceLine::keepForView()
{
  // The last point may still be one from the step before.
  _viewPosition = __presentPosition();
}

double DataTraceLine::finalWidth()
{
  return _finalWidth;
}

Colour DataTraceLine::finalColour()
{
  return _finalColour;
}

double DataTraceLine::length()
{
  return _length;
}

double DataTraceLine::time()
{
  return _time;
}

string DataTraceLine::texture()
{
  return _texture;
}

string DataTraceLine::billboard()
{
  return _billboard;
}

string DataTraceLine::particles()
{
  return _particles;
}

bool DataTraceLine::useParticles()
{
  return _useParticles;
}

bool DataTraceLine::useLine()
{
  return _useLine;
}

bool DataTraceLine::useBillboard()
{
  return _useBillboard;
}

int DataTraceLine::nrOfElements()
{
  return _nrOfElements;
}

bool DataTraceLine::useProjection()
{
  return _project;
}

int DataTraceLine::projectionPlane()
{
  return _projectionPlane;
}
