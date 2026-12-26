#include <yars/physics/bullet/World.h>
#include <yars/physics/bullet/ConstraintSolver.h>

#include <yars/configuration/YarsConfiguration.h>
#include <yars/configuration/data/Data.h>

#include <BulletCollision/CollisionDispatch/btGhostObject.h>
#include <BulletSoftBody/btDefaultSoftBodySolver.h>

#include <iostream>
#include <map>

using namespace std;

World *World::_me = NULL;

World *World::instance()
{
  if (_me == NULL)
  {
    _me = new World();
  }
  return _me;
}

World::World()
{
  _collisionShapesInitialised = false;

#ifdef USE_SOFT_BODIES
  _collisionConfiguration = new btSoftBodyRigidBodyCollisionConfiguration();
#else  // USE_SOFT_BODIES
  _collisionConfiguration = new btDefaultCollisionConfiguration();
#endif // USE_SOFT_BODIES
  _dispatcher = new btCollisionDispatcher(_collisionConfiguration);
  _broadphase = new btDbvtBroadphase();
  _solver = new ConstraintSolver();

#ifdef USE_SOFT_BODIES
  _softBodySolver = new btDefaultSoftBodySolver();
  _world = new btSoftRigidDynamicsWorld(_dispatcher, _broadphase, _solver, _collisionConfiguration, _softBodySolver);
  double x = Data::instance()->current()->environment()->gravitation(0);
  double y = Data::instance()->current()->environment()->gravitation(1);
  double z = Data::instance()->current()->environment()->gravitation(2);
  _world->setGravity(btVector3(x, y, z));
  _world->getWorldInfo().m_gravity.setValue(x, y, z);

#else  // USE_SOFT_BODIES
  _world = new btDiscreteDynamicsWorld(_dispatcher, _broadphase, _solver, _collisionConfiguration);
  double x = Data::instance()->current()->environment()->gravitation(0);
  double y = Data::instance()->current()->environment()->gravitation(1);
  double z = Data::instance()->current()->environment()->gravitation(2);

  _world->setGravity(btVector3(x, y, z));
#endif // USE_SOFT_BODIES

  // btThreadSupportInterface* thread = __createSolverThreadSupport(4);
  // _solver                 = new btParallelConstraintSolver(thread);
  // _world          = new btDiscreteDynamicsWorld(_dispatcher, _broadphase, _solver, _collisionConfiguration);
  // _world->setNumTasks(2);
}

World::~World()
{
  delete _world;
  delete _solver;
  delete _broadphase;
  delete _dispatcher;
  delete _collisionConfiguration;
}

World *World::reset()
{
  delete _me;
  _me = new World();
  return _me;
}

void World::step(double stepSize)
{
  // How often the solver goes over all joints and contacts within this step.
  // Read in every step, since it can change while the simulation runs.
  _world->getSolverInfo().m_numIterations = __YARS_GET_SOLVER_ITERATIONS;
  _world->stepSimulation(__YARS_GET_STEP_SIZE, 10, __YARS_GET_STEP_SIZE);
}

void World::addRigidBody(btRigidBody *rigidBody, unsigned int mask, unsigned int with)
{
  _world->addRigidBody(rigidBody, mask, with);
}

#ifdef USE_SOFT_BODIES
void World::addSoftBody(btSoftBody *softBody, unsigned int mask, unsigned int with)
{
  _world->addSoftBody(softBody, mask, with);
}

void World::addSoftBody(btSoftBody *softBody)
{
  _world->addSoftBody(softBody);
}
#endif // USE_SOFT_BODIES

void World::addRigidBody(btRigidBody *rigidBody)
{
  _world->addRigidBody(rigidBody);
}

void World::addCollistionObject(btCollisionObject *collisionObject)
{
  _world->addCollisionObject(collisionObject,
                             btBroadphaseProxy::SensorTrigger, btBroadphaseProxy::AllFilter & ~btBroadphaseProxy::SensorTrigger);

  if (!_collisionShapesInitialised)
  {
    _world->getPairCache()->setInternalGhostPairCallback(new btGhostPairCallback());
    _collisionShapesInitialised = true;
  }
}

void World::removeRigidBody(btRigidBody *rigidBody)
{
  _world->removeRigidBody(rigidBody);
}

void World::addConstraint(btTypedConstraint *constraint, bool selfCollide)
{
  _world->addConstraint(constraint, !selfCollide);
}

void World::removeConstraint(btTypedConstraint *constraint)
{
  _world->removeConstraint(constraint);
}

bool World::rayTest(const btVector3 &start, const btVector3 &end,
                    btVector3 &hitOut, btScalar maxFraction)
{
  btCollisionWorld::ClosestRayResultCallback rayCallback(start, end);
  if (maxFraction < btScalar(1.0))
    rayCallback.m_closestHitFraction = maxFraction;   // Bullet seeds traversal pruning from this
  _me->_world->rayTest(start, end, rayCallback);
  // Equivalent to hasHit(): RayResultCallback::hasHit() is literally
  // m_collisionObject != 0, unaffected by the preset fraction. Beware
  // when copying this pattern to convex sweeps: ConvexResultCallback's
  // hasHit() is m_closestHitFraction < 1.0, which a preset fraction
  // WOULD make spuriously true — there, this explicit check is required.
  if (rayCallback.m_collisionObject != nullptr)
  {
    hitOut = rayCallback.m_hitPointWorld;
    return true;
  }
  hitOut = end;
  return false;
}

P3D World::rayTest(P3D start, P3D end)
{
  btVector3 _start(start.x, start.y, start.z);
  btVector3 _end(end.x, end.y, end.z);
  btVector3 hit;
  if (rayTest(_start, _end, hit)) return P3D(hit[0], hit[1], hit[2]);
  return end;   // exact original double value, no float round-trip
}

#ifdef USE_SOFT_BODIES
btSoftRigidDynamicsWorld *World::world()
#else  // USE_SOFT_BODIES
btDiscreteDynamicsWorld *World::world()
#endif // USE_SOFT_BODIES
{
  return _world;
}
