#ifndef __SCENE_GRAPH_SHAPES_H__
#define __SCENE_GRAPH_SHAPES_H__

#include <OGRE/OgreManualObject.h>

/**
 * The round surfaces of the bodies. Each of them becomes one section of the
 * object, with the z axis in its middle. "quality" is the number of corners
 * of the circle.
 */
namespace SceneGraphShapes
{
  /** The side of a cylinder or of a cone. */
  void tube(Ogre::ManualObject *object, double bottom, double bottomRadius, double top, double topRadius, int quality);

  /** A flat, round plate that is seen from above (up) or from below. */
  void plate(Ogre::ManualObject *object, double z, double radius, bool up, int quality);

  /** The upper (up) or the lower half of a ball. */
  void dome(Ogre::ManualObject *object, double z, double radius, bool up, int quality);
}

#endif // __SCENE_GRAPH_SHAPES_H__
