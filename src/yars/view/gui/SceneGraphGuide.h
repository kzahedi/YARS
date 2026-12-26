#ifndef __SCENE_GRAPH_GUIDE_H__
#define __SCENE_GRAPH_GUIDE_H__

#include <yars/configuration/data/DataRobot.h>

#include <OGRE/Ogre.h>

#include <memory>
#include <vector>

/**
 * Shows on the ground where a client wants its robot to go, see Guide:
 *
 * - a ring round the robot, with a tip where its front shall point,
 * - an arrow for the wanted velocity, as long as the way of one second,
 * - a line for the path.
 *
 * The element "guide" of the robot file decides about colours and sizes, see
 * DataGuide. If it does not say a size, that follows from how high the body is at
 * the start, so the marks fit to an ant as well as to a person.
 */
class SceneGraphGuide
{
public:
  SceneGraphGuide(DataRobot *robot, Ogre::SceneNode *root, Ogre::SceneManager *sm);

  void update();

private:
  typedef std::vector<Ogre::Vector2> Points;

  void __drawVelocity(double speed);
  void __drawRing();
  void __drawPath(const std::vector<double> &path);
  Ogre::ManualObject *__object(const std::string &what, int order);
  void __begin(Ogre::ManualObject *object, const std::string &colour);
  void __band(Ogre::ManualObject *object, const Points &left, const Points &right, double z);
  void __arrow(Ogre::ManualObject *object, double from, double to, double edge, double z);

  DataRobot *_robot;
  const DataGuide *_look;
  DataObject *_body;
  Ogre::SceneManager *_sceneManager;
  Ogre::SceneNode *_velocityNode;
  Ogre::SceneNode *_ringNode;
  Ogre::SceneNode *_pathNode;
  Ogre::ManualObject *_velocity;
  Ogre::ManualObject *_ring;
  Ogre::ManualObject *_path;
  std::string _edgeMaterial;
  std::string _arrowMaterial;
  std::string _ringMaterial;
  std::string _pathMaterial;
  double _size;
  double _speed;
  std::shared_ptr<const std::vector<double>> _shownPath;
};

#endif // __SCENE_GRAPH_GUIDE_H__
