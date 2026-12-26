#ifndef __SCENE_GRAPH_CYLINDER_NODE_H__
#define __SCENE_GRAPH_CYLINDER_NODE_H__

#include <yars/view/gui/SceneGraphObjectNode.h>
#include <yars/configuration/data/DataCylinder.h>

class SceneGraphCylinderNode : public SceneGraphObjectNode
{
  public:
    SceneGraphCylinderNode(DataCylinder*, Ogre::SceneNode*, Ogre::SceneManager*);
    void update();
    void reset() { update(); };

  private:
    DataCylinder *_data;
    Ogre::ManualObject *_manual;
    RHDimension _dimension;
};

#endif // __SCENE_GRAPH_CYLINDER_NODE_H__


