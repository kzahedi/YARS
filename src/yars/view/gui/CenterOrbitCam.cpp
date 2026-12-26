#include "CenterOrbitCam.h"

#include <yars/util/macros.h>
#include <yars/configuration/YarsConfiguration.h>
#include <yars/configuration/data/Data.h>

CenterOrbitCam::CenterOrbitCam(WindowConfiguration *configuration)
  : FollowCamera(configuration, "CenterOrbit camera")
{
  _distance        = 0;
  _angle           = 0;
  _center          = 0.0;
}

void CenterOrbitCam::init(DataObject *f, DataCamera *cam)
{
  DataCenterOrbitCam *data = Data::instance()->current()->screens()->cameraConfig()->center();
  _camera = cam;
  _angularVelocity = data->speed() * 0.1 * M_PI / (double)__YARS_GET_SIMULATOR_FREQUENCY;
  P3D pos = _camera->position();
  _distance = distXY(_center, pos);
  double x = _center.x - pos.x;
  double y = _center.y - pos.y;
  _angle = atan2(x, y);
}

void CenterOrbitCam::update(P3D way, double steps)
{
  _angle += _angularVelocity * steps;
  P3D pos = _camera->position() + way;
  _distance = distXY(_center, pos);
  _newCameraPosition.x = _center.x + sin(_angle) * _distance;
  _newCameraPosition.y = _center.y + cos(_angle) * _distance;
  _newCameraPosition.z = _camera->position().z;

  _camera->setLookAt(_center);
  _camera->setPosition(_newCameraPosition);
}
