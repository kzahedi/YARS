#include "DataGuide.h"
#include "DataColourFactory.h"

#include <stdexcept>

# define YARS_STRING_ARROW     (char*)"arrow"
# define YARS_STRING_RING      (char*)"ring"
# define YARS_STRING_PATH      (char*)"path"
# define YARS_STRING_WAYPOINT  (char*)"waypoint"
# define YARS_STRING_OBJECT    (char*)"object"
# define YARS_STRING_NAME      (char*)"name"
# define YARS_STRING_VISUALISE (char*)"visualise"
# define YARS_STRING_SIZE      (char*)"size"
# define YARS_STRING_SECONDS   (char*)"seconds"
# define YARS_STRING_ANGLE     (char*)"angle"
# define YARS_STRING_WIDTH     (char*)"width"
# define YARS_STRING_COLOUR    (char*)"colour"
# define YARS_STRING_X         (char*)"x"
# define YARS_STRING_Y         (char*)"y"

DataGuide::DataGuide(DataNode *parent)
  : DataNode(parent),
    _arrowColour(1.0, 0.62, 0.08, 0.95),
    _ringColour(0.25, 0.85, 1.0, 0.95),
    _pathColour(0.92, 0.96, 1.0, 0.6)
{
  _size      = 0.0;
  _seconds   = 1.0;
  _pathWidth = 0.0;
  _visualise = true;
  _useArrow  = true;
  _useRing   = true;
  _usePath   = true;
}

static double number(DataParseElement *element, const string &name)
{
  double value = 0.0;
  element->set(name, value);
  return value;
}

void DataGuide::__setTarget(int index, double value)
{
  if(_start.target.empty()) _start.target.assign(3, 0.0);
  _start.target[index] = value;
}

void DataGuide::add(DataParseElement *element)
{
  if(element->closing(YARS_STRING_GUIDE))
  {
    if(!_points.empty())
    {
      if(!Guide::isValidPath(_points))
        throw std::runtime_error("the path of a guide needs 2 to " + std::to_string(Guide::MOST_PATH_VALUES / 2) +
                                 " waypoints with numbers, but has " + std::to_string(_points.size() / 2));
      _start.path = std::make_shared<const std::vector<double>>(_points);
    }
    current = parent;
  }

  if(element->opening(YARS_STRING_GUIDE))
  {
    element->set(YARS_STRING_VISUALISE, _visualise);
    element->set(YARS_STRING_SIZE,      _size);
  }

  if(element->opening(YARS_STRING_OBJECT)) element->set(YARS_STRING_NAME, _object);

  if(element->opening(YARS_STRING_ARROW))
  {
    element->set(YARS_STRING_VISUALISE, _useArrow);
    element->set(YARS_STRING_SECONDS,   _seconds);
    DataColourFactory::set(_arrowColour, element, YARS_STRING_COLOUR);
    if(element->hasAttriute(YARS_STRING_X)) __setTarget(0, number(element, YARS_STRING_X));
    if(element->hasAttriute(YARS_STRING_Y)) __setTarget(1, number(element, YARS_STRING_Y));
  }

  if(element->opening(YARS_STRING_RING))
  {
    element->set(YARS_STRING_VISUALISE, _useRing);
    DataColourFactory::set(_ringColour, element, YARS_STRING_COLOUR);
    if(element->hasAttriute(YARS_STRING_ANGLE)) __setTarget(2, number(element, YARS_STRING_ANGLE));
  }

  if(element->opening(YARS_STRING_PATH))
  {
    element->set(YARS_STRING_VISUALISE, _usePath);
    element->set(YARS_STRING_WIDTH,     _pathWidth);
    DataColourFactory::set(_pathColour, element, YARS_STRING_COLOUR);
  }

  if(element->opening(YARS_STRING_WAYPOINT))
  {
    _points.push_back(number(element, YARS_STRING_X));
    _points.push_back(number(element, YARS_STRING_Y));
  }
}

DataGuide* DataGuide::copy() const
{
  DataGuide *copy = new DataGuide(*this);
  copy->parent = NULL;
  return copy;
}
