#ifndef __SCENE_GRAPH_CAPPED_CYLINDER_NODE_H__
#define __SCENE_GRAPH_CAPPED_CYLINDER_NODE_H__

#include <yars/view/gui/SceneGraphObjectNode.h>
#include <yars/configuration/data/DataCapsule.h>

class SceneGraphCapsuleNode : public SceneGraphObjectNode
{
  public:
    SceneGraphCapsuleNode(DataCapsule*, Ogre::SceneNode*, Ogre::SceneManager*);
    void update();
    void reset() { update(); };

  private:
    DataCapsule *_data;
    Ogre::ManualObject *_manual;
    RHDimension         _dimension;
};

#endif // __SCENE_GRAPH_CAPPED_CYLINDER_NODE_H__


