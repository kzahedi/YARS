#include "OrbitCam.h"

#include <yars/util/macros.h>
#include <yars/configuration/YarsConfiguration.h>
#include <yars/util/macros.h>
#include <yars/configuration/data/Data.h>
#include <math.h>

OrbitCam::OrbitCam(WindowConfiguration *configuration)
  : FollowCamera(configuration, "Orbit camera")
{
  _distance = 0;
  _angle    = 0;
}

void OrbitCam::init(DataObject *f, DataCamera *cam)
{
  DataOrbitCam *config = Data::instance()->current()->screens()->cameraConfig()->orbit();
  _camera = cam;
  P3D pos = _camera->position();

  _angularVelocity = config->speed();
  _angularVelocity = _angularVelocity * 0.1 * M_PI / (double)__YARS_GET_SIMULATOR_FREQUENCY;

  _lookAtX = config->lookAtX();
  _lookAtY = config->lookAtY();
  _lookAtZ = config->lookAtZ();

  _fromX = config->fromX();
  _fromY = config->fromY();
  _fromZ = config->fromZ();

  followable = f;
  updateFollowablePosition();
  _distance = distXY(_camera->position(), followablePosition);
  x = followablePosition.x - pos.x;
  y = followablePosition.y - pos.y;
  _zOffset   = pos.z - followablePosition.z ;
  _angle = atan2(x, y) + M_PI;

  _lookAtX.setInitialValue(followablePosition.x);
  _lookAtY.setInitialValue(followablePosition.y);
  _lookAtZ.setInitialValue(followablePosition.z);

  _fromX.setInitialValue(pos.x);
  _fromY.setInitialValue(pos.y);
  _fromZ.setInitialValue(pos.z);
}

void OrbitCam::update(P3D way, double steps)
{
  updateFollowablePosition();

  if(way.length() > 0.0)
  {
    P3D pos = _camera->position() + way;
    _distance = distXY(pos, followablePosition);
    newCameraPosition.x = pos.x;
    newCameraPosition.y = pos.y;
    newCameraPosition.z = pos.z;
    _fromX.reset();
    _fromY.reset();
    _fromZ.reset();
    _fromX.setInitialValue(pos.x);
    _fromY.setInitialValue(pos.y);
    _fromZ.setInitialValue(pos.z);
    x = followablePosition.x - pos.x;
    y = followablePosition.y - pos.y;
    _zOffset   = pos.z - followablePosition.z ;
    _angle = atan2(x, y) + M_PI;
  }
  else
  {
    _angle += _angularVelocity * steps;

    newCameraPosition.x = _fromX.advance(followablePosition.x + sin(_angle) * _distance, steps);
    newCameraPosition.y = _fromY.advance(followablePosition.y + cos(_angle) * _distance, steps);
    newCameraPosition.z = _fromZ.advance(followablePosition.z + _zOffset, steps);
  }

  lookAtPosition.x = _lookAtX.advance(followablePosition.x, steps);
  lookAtPosition.y = _lookAtY.advance(followablePosition.y, steps);
  lookAtPosition.z = _lookAtZ.advance(followablePosition.z, steps);

  _camera->setPosition(newCameraPosition);
  _camera->setLookAt(lookAtPosition);
  __YARS_SET_CAMERA_POSITION(newCameraPosition);
}
