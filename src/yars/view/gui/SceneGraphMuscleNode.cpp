#include "SceneGraphMuscleNode.h"
#include "MaterialManager.h"
#include "SceneGraphShapes.h"

#include <yars/defines/defaults.h>
#include <yars/configuration/data/DataCylinder.h>
#include <yars/configuration/data/DataCapsule.h>
#include <yars/configuration/data/DataBox.h>
#include <yars/configuration/data/DataSphere.h>

#include <OGRE/Ogre.h>
#include <OgreEdgeListBuilder.h>

#include <algorithm>

SceneGraphMuscleNode::SceneGraphMuscleNode(DataMuscleActuator *data, Ogre::SceneNode *r, Ogre::SceneManager *sm)
    : SceneGraphObjectNode(r, sm)
{
  _data = data;

  _node = _root->createChildSceneNode();
  _manual = _sceneManager->createManualObject(_data->name());

  // One unit long. The node stretches it to the length of the muscle.
  SceneGraphShapes::tube(_manual, -0.5, __getRadius(0), 0.5, __getRadius(1), DEFAULT_CAPPED_CYLINDER_QUALITY);

  // The colour shows the activity of this muscle, so it cannot share its material with others.
  _material = yars::MaterialManager::instance()->copyMaterial(_data->texture(0), _data->name() + " colour");
  _manual->setMaterial(0, _material);

  if (Ogre::EdgeData *edgeData = _manual->getEdgeList())
  {
    for (auto &edgeGroup : edgeData->edgeGroups)
      const_cast<Ogre::VertexData *>(edgeGroup.vertexData)->prepareForShadowVolume();
  }

  _node->attachObject(_manual);

  update();
}

void SceneGraphMuscleNode::update()
{
  double v = _data->getExternalDesiredValue(0);
  if (v > 0.5)
  {
    v = v - 0.5;
    _material->setDiffuse(1.0, 1.0 - 2.0 * v, 1.0 - 2.0 * v, 1.0);
  }
  else
  {
    _material->setDiffuse(2.0 * v, 2.0 * v, 1.0, 1.0);
  }

  P3D p = _data->getMusclePosition();
  ::Quaternion q = _data->getMuscleQuaternion();
  ::Quaternion r(P3D(M_PI_2, 0.0, M_PI_2));
  q *= r;
  _node->setPosition(Ogre::Vector3(p.x, p.y, p.z));
  _node->setOrientation(Ogre::Quaternion(q.w, q.x, q.y, q.z));
  // Before the first step there is no length yet, and nothing can be stretched to zero.
  _node->setScale(1.0, 1.0, std::max(_data->getMuscleLength(), 0.0001));
}

double SceneGraphMuscleNode::__getRadius(int mode)
{
  double r = 0.0;
  DataObject *obj;
  if (mode == 0)
  {
    obj = _data->destinationAnchor();
  }
  else
  {
    obj = _data->sourceAnchor();
  }

  switch (obj->type())
  {
  case DATA_OBJECT_BOX:
    r = ((DataBox *)obj)->dimension().height;
    break;
  case DATA_OBJECT_SPHERE:
    r = ((DataSphere *)obj)->radius();
    break;
  case DATA_OBJECT_CYLINDER:
    r = ((DataCylinder *)obj)->dimension().radius;
    break;
  case DATA_OBJECT_CAPPED_CYLINDER:
    r = ((DataCapsule *)obj)->dimension().radius;
    break;
  }

  return r;
}
