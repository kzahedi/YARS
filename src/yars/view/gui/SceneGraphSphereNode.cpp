#include "SceneGraphSphereNode.h"
#include "MaterialManager.h"
#include "OgreHandler.h"
#include "SceneGraphShapes.h"

#include <yars/defines/defaults.h>

#include <OGRE/Ogre.h>
#include <OgreEdgeListBuilder.h>

SceneGraphSphereNode::SceneGraphSphereNode(
    DataSphere *data, Ogre::SceneNode *r, Ogre::SceneManager *sm)
    : SceneGraphObjectNode(r, sm)
{
  _data = data;
  _node = _root->createChildSceneNode();
  _manual = _sceneManager->createManualObject(_data->name());

  SceneGraphShapes::dome(_manual, 0.0, _data->radius(), true, DEFAULT_CAPPED_CYLINDER_QUALITY);
  SceneGraphShapes::dome(_manual, 0.0, _data->radius(), false, DEFAULT_CAPPED_CYLINDER_QUALITY);

  // Use MaterialManager to resolve material names
  std::string materialName = _data->texture();
  materialName = MaterialManager::instance()->resolveMaterialName(materialName);

  for (unsigned int i = 0; i < _manual->getNumSections(); i++)
    _manual->setMaterialName(i, materialName, Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME);

  if (Ogre::EdgeData *edgeData = _manual->getEdgeList())
  {
    for (auto &edgeGroup : edgeData->edgeGroups)
      const_cast<Ogre::VertexData *>(edgeGroup.vertexData)->prepareForShadowVolume();
  }

  _node->attachObject(_manual);

  update();
}

void SceneGraphSphereNode::update()
{
  Pose pose = _data->pose();
  ::Quaternion q = pose.q;
  P3D p = pose.position;
  _node->setPosition(Ogre::Vector3(p.x, p.y, p.z));
  _node->setOrientation(Ogre::Quaternion(q.w, q.x, q.y, q.z));
}
