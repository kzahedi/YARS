#include "SceneGraphLightSourceNode.h"
#include "SceneGraphShapes.h"

#include <yars/defines/defaults.h>

SceneGraphLightSourceNode::SceneGraphLightSourceNode(
    DataPointLightSource *data, Ogre::SceneNode* r, Ogre::SceneManager* sm)
  : SceneGraphObjectNode(r,sm)
{
  _data = data;
  _node   = _root->createChildSceneNode();
  _manual = _sceneManager->createManualObject(_data->name());

  SceneGraphShapes::dome(_manual, 0.0, _data->size(), true, DEFAULT_CAPPED_CYLINDER_QUALITY);
  SceneGraphShapes::dome(_manual, 0.0, _data->size(), false, DEFAULT_CAPPED_CYLINDER_QUALITY);
  // for(unsigned int i = 0; i < _manual->getNumSections(); i++) _manual->setMaterialName(i, _data->texture());

  // Ogre::EdgeData::EdgeGroupList::iterator itShadow, itEndShadow;
  // for( itShadow=_manual->getEdgeList()->edgeGroups.begin(), itEndShadow=_manual->getEdgeList()->edgeGroups.end(); itShadow!=itEndShadow; itShadow++ )
    // const_cast<Ogre::VertexData*>((*itShadow).vertexData)->prepareForShadowVolume();

  _node->attachObject(_manual);

  update();
}

void SceneGraphLightSourceNode::update()
{
  P3D          p = _data->position();
  _node->setPosition(Ogre::Vector3(p.x, p.y, p.z));
}
