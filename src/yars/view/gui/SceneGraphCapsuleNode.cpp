#include "SceneGraphCapsuleNode.h"
#include "OgreHandler.h"
#include "SceneGraphShapes.h"

#include <yars/defines/defaults.h>

// #include <OGRE/Ogre.h>
#include <OgreEdgeListBuilder.h>

SceneGraphCapsuleNode::SceneGraphCapsuleNode(
    DataCapsule *data, Ogre::SceneNode *r, Ogre::SceneManager *sm)
    : SceneGraphObjectNode(r, sm)
{
  _data = data;
  _dimension = _data->dimension();

  _node = _root->createChildSceneNode(_data->name());
  _manual = _sceneManager->createManualObject(_data->name());

  double z = _dimension.height / 2.0;
  double radius = _dimension.radius;
  SceneGraphShapes::tube(_manual, -z, radius, z, radius, DEFAULT_CAPPED_CYLINDER_QUALITY);
  SceneGraphShapes::dome(_manual, z, radius, true, DEFAULT_CAPPED_CYLINDER_QUALITY);
  SceneGraphShapes::dome(_manual, -z, radius, false, DEFAULT_CAPPED_CYLINDER_QUALITY);

  _manual->setMaterialName(0, _data->texture(2), Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME);
  _manual->setMaterialName(1, _data->texture(0), Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME);
  _manual->setMaterialName(2, _data->texture(1), Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME);

  if (Ogre::EdgeData *edgeData = _manual->getEdgeList())
  {
    for (auto &edgeGroup : edgeData->edgeGroups)
      const_cast<Ogre::VertexData *>(edgeGroup.vertexData)->prepareForShadowVolume();
  }

  _node->attachObject(_manual);

  update();
}

void SceneGraphCapsuleNode::update()
{
  Pose pose = _data->pose();
  ::Quaternion q = pose.q;
  P3D p = pose.position;
  _node->setPosition(Ogre::Vector3(p.x, p.y, p.z));
  _node->setOrientation(Ogre::Quaternion(q.w, q.x, q.y, q.z));
}
