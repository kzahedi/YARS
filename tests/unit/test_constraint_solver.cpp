#include <gtest/gtest.h>

#include <yars/physics/bullet/ConstraintSolver.h>

#include <btBulletDynamicsCommon.h>
#include <BulletDynamics/ConstraintSolver/btGeneric6DofSpring2Constraint.h>

#include <cstring>
#include <memory>
#include <random>
#include <vector>

// YARS's solver must give the same as Bullet's to the last bit, because trained
// robots depend on it. Repeat this after each update of Bullet.
namespace
{

class Scene
{
  public:
    Scene(btSequentialImpulseConstraintSolver *solver, int seed, int iterations, bool cone)
      : _dispatcher(&_configuration), _solver(solver), _world(&_dispatcher, &_broadphase, solver, &_configuration)
    {
      _world.getSolverInfo().m_numIterations = iterations;
      std::mt19937 random(seed);
      std::uniform_real_distribution<float> unit(0.0f, 1.0f);

      btTransform ground(btQuaternion(btVector3(1, 0, 0), 0.05f), btVector3(0, 0, -1));
      add(new btBoxShape(btVector3(50, 50, 1)), 0.0f, ground, 0.8f);

      for (int robot = 0; robot < 3; robot++)
      {
        const btVector3 at(robot * 1.1f, 0, 1.0f + unit(random));
        btRigidBody *body = add(new btBoxShape(btVector3(0.4f, 0.6f, 0.15f)), 5.0f, btTransform(btQuaternion(0.1f, 0.2f, unit(random)), at), 0.5f);
        for (int leg = 0; leg < 7; leg++)
        {
          const btVector3 hip(leg % 2 ? 0.5f : -0.5f, -0.6f + 0.2f * leg, 0);
          btTransform t = body->getWorldTransform() * btTransform(btQuaternion::getIdentity(), hip * 1.4f);
          btCollisionShape *shape = leg % 3 ? (btCollisionShape *)new btCapsuleShape(0.05f, 0.4f) : new btSphereShape(0.12f);
          btRigidBody *b = add(shape, 0.2f + unit(random), t, unit(random));
          join(cone && leg == 6 ? 6 : leg % 6, *body, *b, hip, 1.0f + 20 * unit(random), unit(random) - 0.5f);
        }
      }
      // A pile: many contacts, also between moving bodies
      for (int i = 0; i < 12; i++)
        add(new btBoxShape(btVector3(0.1f, 0.12f, 0.08f)), 0.5f, btTransform(btQuaternion(unit(random), unit(random), 0), btVector3(-2 + 0.1f * unit(random), 0, 0.3f + 0.25f * i)), 0.7f);
    }

    ~Scene()
    {
      for (auto &j : _joints) _world.removeConstraint(j.get());
      for (auto &b : _bodies) _world.removeRigidBody(b.get());
    }

    void step() { _world.stepSimulation(0.005f, 0, 0.005f); }

    std::vector<float> state() const
    {
      std::vector<float> all;
      for (const auto &b : _bodies)
      {
        const btTransform &t = b->getWorldTransform();
        const btQuaternion q = t.getRotation();
        const btVector3 &v = b->getLinearVelocity(), &w = b->getAngularVelocity();
        for (int i = 0; i < 3; i++) { all.push_back(t.getOrigin()[i]); all.push_back(v[i]); all.push_back(w[i]); }
        for (int i = 0; i < 4; i++) all.push_back(q[i]);
      }
      for (const auto &j : _joints) all.push_back(j->getAppliedImpulse());
      return all;
    }

  private:
    btRigidBody *add(btCollisionShape *shape, float mass, const btTransform &t, float friction)
    {
      _shapes.emplace_back(shape);
      btVector3 inertia(0, 0, 0);
      if (mass > 0) shape->calculateLocalInertia(mass, inertia);
      btRigidBody::btRigidBodyConstructionInfo info(mass, nullptr, shape, inertia);
      info.m_startWorldTransform = t;
      info.m_friction = friction;
      _bodies.push_back(std::make_unique<btRigidBody>(info));
      _bodies.back()->setActivationState(DISABLE_DEACTIVATION);
      _world.addRigidBody(_bodies.back().get());
      return _bodies.back().get();
    }

    void join(int kind, btRigidBody &a, btRigidBody &b, const btVector3 &hip, float force, float speed)
    {
      const btTransform inA(btQuaternion(0, 0.3f, 0), hip), inB = b.getWorldTransform().inverse() * a.getWorldTransform() * inA;
      btTypedConstraint *joint = nullptr;
      if (kind == 0 || kind == 1)
      {
        auto *h = new btHingeConstraint(a, b, inA, inB);
        h->setLimit(-0.6f, 0.6f);
        if (kind == 0) h->enableAngularMotor(true, speed, force);
        joint = h;
      }
      if (kind == 2)
      {
        auto *s = new btSliderConstraint(a, b, inA, inB, true);
        s->setLowerLinLimit(-0.1f); s->setUpperLinLimit(0.1f); s->setLowerAngLimit(0); s->setUpperAngLimit(0);
        s->setPoweredLinMotor(true); s->setTargetLinMotorVelocity(speed); s->setMaxLinMotorForce(force);
        joint = s;
      }
      if (kind == 3)
      {
        auto *g = new btGeneric6DofSpring2Constraint(a, b, inA, inB);
        g->setLinearLowerLimit(btVector3(0, 0, 0)); g->setLinearUpperLimit(btVector3(0, 0, 0));
        g->setAngularLowerLimit(btVector3(-0.5f, 0, -0.5f)); g->setAngularUpperLimit(btVector3(0.5f, 0, 0.5f));
        g->enableMotor(3, true); g->setTargetVelocity(3, speed); g->setMaxMotorForce(3, force);
        g->enableSpring(5, true); g->setStiffness(5, 30.0f); g->setDamping(5, 1.0f);
        joint = g;
      }
      if (kind == 4) joint = new btPoint2PointConstraint(a, b, inA.getOrigin(), inB.getOrigin());
      if (kind == 5) joint = new btFixedConstraint(a, b, inA, inB);
      if (kind == 6) joint = new btConeTwistConstraint(a, b, inA, inB); // Bullet's own code does this one
      _joints.emplace_back(joint);
      _world.addConstraint(joint, true);
    }

    btDefaultCollisionConfiguration _configuration;
    btCollisionDispatcher _dispatcher;
    btDbvtBroadphase _broadphase;
    std::unique_ptr<btSequentialImpulseConstraintSolver> _solver;
    btDiscreteDynamicsWorld _world;
    std::vector<std::unique_ptr<btCollisionShape>> _shapes;
    std::vector<std::unique_ptr<btRigidBody>> _bodies;
    std::vector<std::unique_ptr<btTypedConstraint>> _joints;
};

void compare(int seed, int iterations, bool cone)
{
  Scene bullet(new btSequentialImpulseConstraintSolver(), seed, iterations, cone);
  Scene yars(new ConstraintSolver(), seed, iterations, cone);
  const std::vector<float> start = bullet.state();
  for (int step = 1; step <= 400; step++)
  {
    bullet.step();
    yars.step();
    const std::vector<float> a = bullet.state(), b = yars.state();
    ASSERT_EQ(a.size(), b.size());
    ASSERT_EQ(std::memcmp(a.data(), b.data(), a.size() * sizeof(float)), 0)
        << "different from step " << step << " on, seed " << seed << ", " << iterations << " iterations";
  }
  ASSERT_NE(bullet.state(), start) << "nothing moved";
}

} // namespace

TEST(ConstraintSolverTest, SameAsBulletWithAllJoints)
{
  for (int seed = 1; seed <= 4; seed++)
    for (int iterations : {1, 10, 125}) compare(seed, iterations, false);
}

TEST(ConstraintSolverTest, SameAsBulletWithAJointThatItLeavesToBullet)
{
  compare(1, 10, true);
}
