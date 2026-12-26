#include <yars/physics/bullet/BulletPhysics.h>
#include <yars/view/console/ConsoleView.h>
#include <yars/configuration/YarsConfiguration.h>
#include <yars/configuration/data/Data.h>
#include <yars/configuration/data/ViewCopy.h>
#include <yars/physics/bullet/CollisionCallback.h>

BulletPhysics::BulletPhysics()
{
  Y_DEBUG("BulletPhysics constructor called.");
  CollisionCallback::instance();
  _resetCalled = false;
}

BulletPhysics::~BulletPhysics()
{
  Y_DEBUG("BulletPhysics destructor called.");
}

void BulletPhysics::init()
{
  Y_DEBUG("BulletPhysics init done.");
  _reset = false;
  _quit = false;
  _world = World::instance();
  _environment = new Environment();
  _robots = new Robots();

  __initWorld();

  Y_DEBUG("BulletPhysics init done.");
}

void BulletPhysics::__deinit()
{
}

void BulletPhysics::reset()
{
  _resetCalled = true;
  Y_DEBUG("BulletPhysics reset called.");

  // The world first. While it is deleted, it still uses the bodies and the
  // constraints that belong to the environment and to the robots.
  World::remove();
  delete _environment;
  delete _robots;

  Data::instance()->initialise(0);
  _world = World::instance();
  _environment = new Environment();
  _robots = new Robots();

  __initWorld();
  _resetCalled = false;
}

void BulletPhysics::close()
{
}

void BulletPhysics::step()
{
  if (_resetCalled == true)
    return;
  Y_DEBUG("BulletPhysics step called.");
  // cout << "BulletPhysics step called." << endl;
  {
    // Without the controllers, because they may wait for a client.
    ViewCopy::Change change;
    _environment->prePhysicsUpdate();
    _robots->prePhysicsUpdate();
    _world->step(__YARS_GET_STEP_SIZE);
    _robots->postPhysicsUpdate();
    _environment->postPhysicsUpdate();
  }
  if (__YARS_GET_USE_CONTROLLER == true)
  {
    _robots->controllerUpdate();
  }
  _reset = _robots->isReset();
  _quit = _robots->isQuit();
}

bool BulletPhysics::isReset()
{
  return _reset;
}

bool BulletPhysics::isQuit()
{
  return _quit;
}

void BulletPhysics::__initWorld()
{
  int worldMask = 1;
  int worldCollideWith = 0xffffff;

  for (auto &o : *_environment)
  {
    if (o->rigidBody() != NULL)
    {
      _world->addRigidBody(o->rigidBody(), worldMask, worldCollideWith);
    }
  }

  int index = 2;
  for (auto &m : *_robots)
  {
    index++;
    int robotMask = (1 << index);
    int robotCollideWith = ~robotMask;
    if (m->selfCollide())
      robotCollideWith = 0xffffff;
    for (auto o = m->o_begin(); o != m->o_end(); ++o)
    {
      if (*o != nullptr)
      {
        if ((*o)->rigidBody() != NULL)
        {
          _world->addRigidBody((*o)->rigidBody(), robotMask, robotCollideWith);
        }
#ifdef USE_SOFT_BODIES
        if ((*o)->softBody() != NULL)
        {
          _world->addSoftBody((*o)->softBody(), robotMask, robotCollideWith);
        }
#endif // USE_SOFT_BODIES
      }
    }

    for (auto a = m->a_begin(); a != m->a_end(); ++a)
    {
      if ((*a)->constraint() != NULL)
      {
        // false -> connected things don't collide
        _world->addConstraint((*a)->constraint(), false);
      }
      if ((*a)->c_size() > 0)
      {
        for (auto i = (*a)->c_begin(); i != (*a)->c_end(); ++i)
        {
          _world->addConstraint(*i, false);
        }
      }
    }
  }
}
