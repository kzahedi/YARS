#include "SceneGraphJointAxisVisualisationNode.h"
#include "SceneGraphShapes.h"

#include <yars/defines/defaults.h>
#include <yars/configuration/data/Data.h>

SceneGraphJointAxisVisualisationNode::SceneGraphJointAxisVisualisationNode(
    DataActuator *data, Ogre::SceneNode* r, Ogre::SceneManager* sm)
  : SceneGraphObjectNode(r,sm)
{
  _data = data;
  _dimension = Data::instance()->current()->screens()->jointsVisualisationDimension();

  stringstream oss;

  _node   = _root->createChildSceneNode();

  oss.str("");
  oss << _data->name() << " visualisation X";
  _manualX = _sceneManager->createManualObject(oss.str());
  __axis(_manualX);
  _manualX->setMaterialName(0, Data::instance()->current()->screens()->xAxisTexture(), Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME);
  _manualX->setMaterialName(1, Data::instance()->current()->screens()->xAxisTexture(), Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME);
  _manualX->setMaterialName(2, Data::instance()->current()->screens()->xAxisTexture(), Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME);
  ::Quaternion qX(P3D(0, M_PI_2, 0));
  Ogre::SceneNode *nodeX = _node->createChildSceneNode();
  nodeX->setOrientation(Ogre::Quaternion(qX.w, qX.x, qX.y, qX.z));
  nodeX->attachObject(_manualX);

  oss.str("");
  oss << _data->name() << " visualisation Y";
  _manualY = _sceneManager->createManualObject(oss.str());
  __axis(_manualY);
  _manualY->setMaterialName(0, Data::instance()->current()->screens()->yAxisTexture(), Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME);
  _manualY->setMaterialName(1, Data::instance()->current()->screens()->yAxisTexture(), Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME);
  _manualY->setMaterialName(2, Data::instance()->current()->screens()->yAxisTexture(), Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME);
  ::Quaternion qY(P3D(-M_PI_2, 0, 0));
  Ogre::SceneNode *nodeY = _node->createChildSceneNode();
  nodeY->setOrientation(Ogre::Quaternion(qY.w, qY.x, qY.y, qY.z));
  nodeY->attachObject(_manualY);

  oss.str("");
  oss << _data->name() << " visualisation Z";
  _manualZ = _sceneManager->createManualObject(oss.str());
  __axis(_manualZ);
  _manualZ->setMaterialName(0, Data::instance()->current()->screens()->zAxisTexture(), Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME);
  _manualZ->setMaterialName(1, Data::instance()->current()->screens()->zAxisTexture(), Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME);
  _manualZ->setMaterialName(2, Data::instance()->current()->screens()->zAxisTexture(), Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME);
  ::Quaternion qZ(P3D(0, 0, 0));
  Ogre::SceneNode *nodeZ = _node->createChildSceneNode();
  nodeZ->setOrientation(Ogre::Quaternion(qZ.w, qZ.x, qZ.y, qZ.z));
  nodeZ->attachObject(_manualZ);

  update();
}

void SceneGraphJointAxisVisualisationNode::update()
{
  P3D        p = _data->getCurrentAxisPosition();
  Quaternion q = _data->getCurrentAxisOrientation();
  _node->setPosition(Ogre::Vector3(p.x, p.y, p.z));
  _node->setOrientation(Ogre::Quaternion(q.w, q.x, q.y, q.z));
}

void SceneGraphJointAxisVisualisationNode::__axis(Ogre::ManualObject *manual)
{
  double length = _dimension.height / 2.0;
  double r      = _dimension.radius;
  SceneGraphShapes::plate(manual, length, r, true, 2 * DEFAULT_CAPPED_JOINT_AXIS_VISUALISATION_QUALITY);
  SceneGraphShapes::plate(manual, 0.0, r, false, 2 * DEFAULT_CAPPED_JOINT_AXIS_VISUALISATION_QUALITY);
  SceneGraphShapes::tube(manual, 0.0, r, length, r, DEFAULT_CAPPED_JOINT_AXIS_VISUALISATION_QUALITY);
  manual->setCastShadows(false);
}

Ogre::Quaternion SceneGraphJointAxisVisualisationNode::__calculateAxisX(P3D axis)
{
  Ogre::Vector3 defaultAxis(1.0, 0.0, 0.0);
  Ogre::Vector3 desiredAxis(axis.x, axis.y, axis.z);
  defaultAxis.normalise();
  desiredAxis.normalise();
  Ogre::Vector3 rotationAxis = defaultAxis.crossProduct(desiredAxis);
  Ogre::Quaternion q;

  if(rotationAxis.length() < 0.0000001)
  {
    if(desiredAxis.x > 0) q = Ogre::Quaternion(Ogre::Radian(0.0),  Ogre::Vector3(0.0,1.0,0.0));
    else                  q = Ogre::Quaternion(Ogre::Radian(M_PI), Ogre::Vector3(0.0,1.0,0.0));
  }
  else
  {
    Ogre::Real angle = acos(defaultAxis.dotProduct(desiredAxis));
    q                = Ogre::Quaternion(Ogre::Radian(angle), rotationAxis);
  }
  return q;
}
