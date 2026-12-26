#include "OffsetCam.h"

#include <yars/configuration/data/Data.h>

OffsetCam::OffsetCam(WindowConfiguration *configuration)
  : FollowCamera(configuration, "Offset camera")
{ }

void OffsetCam::init(DataObject *f, DataCamera *cam)
{
  DataOffsetCam *data = Data::instance()->current()->screens()->cameraConfig()->offset();
  _camera = cam;
  followable = f;

  _lookAtX = data->lookAtX();
  _lookAtY = data->lookAtY();
  _lookAtZ = data->lookAtZ();

  _fromX = data->fromX();
  _fromY = data->fromY();
  _fromZ = data->fromZ();

  updateFollowablePosition();
  updatePositionOffset();

  distance = _camera->position() - followablePosition;

  _lookAtX.setInitialValue(followablePosition.x);
  _lookAtY.setInitialValue(followablePosition.y);
  _lookAtZ.setInitialValue(followablePosition.z);

  _fromX.setInitialValue(configuration->cameraPosition.x);
  _fromY.setInitialValue(configuration->cameraPosition.y);
  _fromZ.setInitialValue(configuration->cameraPosition.z);

}

void OffsetCam::update(P3D way, double steps)
{
  if(followable == NULL) return;
  updateFollowablePosition();

  distance += way;

  lookAtPosition.x = _lookAtX.advance(followablePosition.x, steps);
  lookAtPosition.y = _lookAtY.advance(followablePosition.y, steps);
  lookAtPosition.z = _lookAtZ.advance(followablePosition.z, steps);

  newCameraPosition.x = _fromX.advance(followablePosition.x + distance.x, steps);
  newCameraPosition.y = _fromY.advance(followablePosition.y + distance.y, steps);
  newCameraPosition.z = _fromZ.advance(followablePosition.z + distance.z, steps);

  _camera->setPosition(newCameraPosition);
  _camera->setLookAt(lookAtPosition);
}
