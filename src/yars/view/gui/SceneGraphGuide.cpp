#include "SceneGraphGuide.h"
#include "MaterialManager.h"

#include <algorithm>
#include <cmath>
#include <sstream>

// All lengths are shares of the size of the robot, see the constructor.
static const double RING        = 0.42;  // radius
static const double RING_WIDTH  = 0.035;
static const double TIP         = 0.17;  // how far the tip of the ring reaches out
static const double SHAFT       = 0.075; // width of the arrow
static const double HEAD        = 0.21;  // width and
static const double HEAD_LENGTH = 0.22;  // length of its head
static const double PATH        = 0.06;  // width of the line
static const double EDGE        = 0.014; // of the dark edge round everything
static const double HEIGHT      = 0.006; // above the ground, and between two layers
static const double SLOWEST     = 0.02;  // m/s, no arrow below this
static const int    CORNERS     = 72;

// A dark edge, so that every colour can be seen on every ground
static const Ogre::ColourValue DARK(0.02f, 0.03f, 0.05f, 0.55f);

static std::string material(const Ogre::ColourValue &c)
{
  std::stringstream name;
  name << "RTSS_Plain_" << std::hex << c.getAsBYTE();
  return MaterialManager::instance()->plainMaterial(name.str(), c);
}

static std::string material(Colour c)
{
  return material(Ogre::ColourValue(c.red(), c.green(), c.blue(), c.alpha()));
}

SceneGraphGuide::SceneGraphGuide(DataRobot *robot, Ogre::SceneNode *root, Ogre::SceneManager *sm)
{
  _robot        = robot;
  _body         = *robot->g_begin();
  for (auto g = robot->g_begin(); g != robot->g_end(); ++g)
    if ((*g)->name() == robot->guideLook()->object()) _body = *g;
  _sceneManager = sm;
  _speed        = -1.0;
  _size         = robot->guideLook()->size();
  if (!(_size > 0.0)) _size = _body->pose().position.z;
  if (!(_size > 0.0)) _size = 1.0;

  _look   = robot->guideLook();
  _edgeMaterial   = material(DARK);
  _arrowMaterial  = material(_look->arrowColour());
  _ringMaterial   = material(_look->ringColour());
  _pathMaterial   = material(_look->pathColour());

  _path     = __object("path", 0);
  _ring     = __object("direction", 1);
  _velocity = __object("velocity", 2);

  _pathNode     = root->createChildSceneNode();
  _ringNode     = root->createChildSceneNode();
  _velocityNode = root->createChildSceneNode();
  _pathNode->attachObject(_path);
  _ringNode->attachObject(_ring);
  _velocityNode->attachObject(_velocity);

  __drawRing();
  _pathNode->setVisible(false);
  _ringNode->setVisible(false);
  _velocityNode->setVisible(false);
}

void SceneGraphGuide::update()
{
  const Guide &guide = _robot->guide();

  if (guide.path != _shownPath)
  {
    _shownPath = guide.path;
    const bool shown = _look->usePath() && _shownPath != nullptr && !_shownPath->empty();
    if (shown) __drawPath(*_shownPath);
    _pathNode->setVisible(shown);
  }

  const bool wanted = guide.target.size() == 3;
  _ringNode->setVisible(wanted && _look->useRing());
  const double speed = wanted ? std::hypot(guide.target[0], guide.target[1]) : 0.0;
  _velocityNode->setVisible(speed > SLOWEST && _look->useArrow());
  if (!wanted) return;

  const P3D p = _body->pose().position;
  _ringNode->setPosition(p.x, p.y, 0.0);
  _ringNode->setOrientation(Ogre::Quaternion(Ogre::Degree(guide.target[2]), Ogre::Vector3::UNIT_Z));
  if (speed > SLOWEST)
  {
    if (speed != _speed) __drawVelocity(speed);
    _velocityNode->setPosition(p.x, p.y, 0.0);
    _velocityNode->setOrientation(Ogre::Quaternion(Ogre::Radian(std::atan2(guide.target[1], guide.target[0])), Ogre::Vector3::UNIT_Z));
  }
}

Ogre::ManualObject *SceneGraphGuide::__object(const std::string &what, int order)
{
  Ogre::ManualObject *o = _sceneManager->createManualObject(_robot->name() + " wanted " + what + " " + std::to_string((size_t)this));
  o->setDynamic(true);
  o->setCastShadows(false);
  // Flat things in nearly the same place cannot be sorted by their distance, so the order is said here.
  o->setRenderQueueGroupAndPriority(Ogre::RENDER_QUEUE_MAIN, 100 + order);
  return o;
}

void SceneGraphGuide::__begin(Ogre::ManualObject *object, const std::string &colour)
{
  object->begin(colour, Ogre::RenderOperation::OT_TRIANGLE_LIST, Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME);
}

/** The surface between two lines with the same number of points, seen from above. */
void SceneGraphGuide::__band(Ogre::ManualObject *object, const Points &left, const Points &right, double z)
{
  const uint32_t first = object->getCurrentVertexCount();
  for (size_t i = 0; i < left.size(); i++)
  {
    for (const Ogre::Vector2 &p : {left[i], right[i]})
    {
      object->position(p.x, p.y, z);
      object->normal(0, 0, 1);
    }
  }
  for (uint32_t i = first; i + 3 < first + 2 * left.size(); i += 2)
  {
    object->triangle(i, i + 1, i + 2);
    object->triangle(i + 1, i + 3, i + 2);
  }
}

void SceneGraphGuide::__arrow(Ogre::ManualObject *object, double from, double to, double edge, double z)
{
  // A slow target has a small head, so that the length still says the speed.
  const double part  = std::min(1.0, (to - from) / (1.6 * HEAD_LENGTH * _size));
  const double shaft = 0.5 * SHAFT * _size * part + edge;
  const double head  = 0.5 * HEAD * _size * part;
  const double neck  = to - HEAD_LENGTH * _size * part;
  // The edge has the same width along the slopes of the head.
  const double slope = std::hypot(head, to - neck) / head;
  const double tip   = to + edge * slope;
  const double wide  = head * (tip - (neck - edge)) / (to - neck);
  __band(object, {{Ogre::Real(from - edge), Ogre::Real(shaft)}, {Ogre::Real(neck - edge), Ogre::Real(shaft)}},
                 {{Ogre::Real(from - edge), Ogre::Real(-shaft)}, {Ogre::Real(neck - edge), Ogre::Real(-shaft)}}, z);
  __band(object, {{Ogre::Real(neck - edge), Ogre::Real(wide)}, {Ogre::Real(tip), 0}},
                 {{Ogre::Real(neck - edge), Ogre::Real(-wide)}, {Ogre::Real(tip), 0}}, z);
}

void SceneGraphGuide::__drawVelocity(double speed)
{
  const double from = (RING + RING_WIDTH + TIP + 0.05) * _size;
  _speed = speed;
  _velocity->clear();
  __begin(_velocity, _edgeMaterial);
  __arrow(_velocity, from, from + speed * _look->seconds(), EDGE * _size, 3 * HEIGHT * _size);
  _velocity->end();
  __begin(_velocity, _arrowMaterial);
  __arrow(_velocity, from, from + speed * _look->seconds(), 0.0, 4 * HEIGHT * _size);
  _velocity->end();
}

void SceneGraphGuide::__drawRing()
{
  for (const bool dark : {true, false})
  {
    const double edge  = dark ? EDGE : 0.0;
    const double z     = (dark ? 3 : 4) * HEIGHT * _size;
    Points outer, inner;
    __begin(_ring, dark ? _edgeMaterial : _ringMaterial);
    for (int i = 0; i <= CORNERS; i++)
    {
      const double a = 2.0 * M_PI * i / CORNERS;
      outer.push_back(Ogre::Vector2(std::cos(a), std::sin(a)) * (RING + RING_WIDTH + edge) * _size);
      inner.push_back(Ogre::Vector2(std::cos(a), std::sin(a)) * (RING - edge) * _size);
    }
    // Counted against the clock, the outer line is on the right.
    __band(_ring, inner, outer, z);
    const double foot = RING + RING_WIDTH + (dark ? EDGE : -0.004);
    const double half = 0.13 + 1.6 * edge;
    __band(_ring, {{Ogre::Real(foot * _size), Ogre::Real(half * _size)}, {Ogre::Real((RING + RING_WIDTH + TIP + 1.6 * edge) * _size), 0}},
                  {{Ogre::Real(foot * _size), Ogre::Real(-half * _size)}, {Ogre::Real((RING + RING_WIDTH + TIP + 1.6 * edge) * _size), 0}}, z);
    _ring->end();
  }
}

void SceneGraphGuide::__drawPath(const std::vector<double> &path)
{
  Points points;
  for (size_t i = 0; i + 1 < path.size(); i += 2)
  {
    const Ogre::Vector2 p(path[i], path[i + 1]);
    if (points.empty() || points.back().distance(p) > 1e-4 * _size) points.push_back(p);
  }
  _path->clear();
  if (points.size() < 2) return;
  for (const bool dark : {true, false})
  {
    const double width = _look->pathWidth() > 0.0 ? _look->pathWidth() : PATH * _size;
    const double half = 0.5 * width + (dark ? EDGE * _size : 0.0);
    Points left, right;
    for (size_t i = 0; i < points.size(); i++)
    {
      // At a corner the two edges meet in the middle between the directions before and after it.
      Ogre::Vector2 before = i > 0 ? points[i] - points[i - 1] : Ogre::Vector2::ZERO;
      Ogre::Vector2 after  = i + 1 < points.size() ? points[i + 1] - points[i] : Ogre::Vector2::ZERO;
      before.normalise();
      after.normalise();
      Ogre::Vector2 along = before + after;
      if (along.normalise() < 1e-3) along = before; // it turns back
      const Ogre::Vector2 aside(-along.y, along.x);
      const Ogre::Vector2 &one = i > 0 ? before : after;
      const double wider = 1.0 / std::max(0.4, double(along.dotProduct(one)));
      left.push_back(points[i] + aside * half * wider);
      right.push_back(points[i] - aside * half * wider);
    }
    __begin(_path, dark ? _edgeMaterial : _pathMaterial);
    __band(_path, left, right, (dark ? 1 : 2) * HEIGHT * _size);
    _path->end();
  }
}
