#ifndef __SCENE_GRAPH_MUSCLE_NODE_H__
#define __SCENE_GRAPH_MUSCLE_NODE_H__

#include <yars/view/gui/SceneGraphObjectNode.h>
#include <yars/configuration/data/DataMuscleActuator.h>

class SceneGraphMuscleNode : public SceneGraphObjectNode
{
public:
  SceneGraphMuscleNode(DataMuscleActuator *, Ogre::SceneNode *, Ogre::SceneManager *);
  void update();
  void reset() { update(); };

private:
  double __getRadius(int);

  DataMuscleActuator *_data;
  Ogre::ManualObject *_manual;
  Ogre::MaterialPtr _material;
};

#endif // __SCENE_GRAPH_CYLINDER_NODE_H__
