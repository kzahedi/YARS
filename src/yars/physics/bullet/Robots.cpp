#include <yars/physics/bullet/Robots.h>

#include <yars/configuration/YarsConfiguration.h>

Robots::Robots()
{
  _reset = false;
  _quit  = false;
  DataRobots *robots = __YARS_GET_ROBOTS;
  if (robots == NULL) return;

  for (auto *i : *robots) push_back(std::make_unique<Robot>(i));
}

void Robots::prePhysicsUpdate()
{
  _reset = false;
  _quit  = false;
  for (auto &robot : *this) robot->prePhysicsUpdate();
}

void Robots::postPhysicsUpdate()
{
  for (auto &robot : *this)
  {
    robot->postPhysicsUpdate();
    _reset |= robot->isReset();
    _quit  |= robot->isQuit();
  }
}

void Robots::controllerUpdate()
{
  for (auto &robot : *this) robot->controllerUpdate();
}

bool Robots::isReset()
{
  return _reset;
}

bool Robots::isQuit()
{
  return _quit;
}

void Robots::reset()
{
  for (auto &robot : *this) robot->reset();
}
