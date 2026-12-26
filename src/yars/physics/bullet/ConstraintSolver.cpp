#include <yars/physics/bullet/ConstraintSolver.h>

#include <BulletDynamics/ConstraintSolver/btTypedConstraint.h>

#include <algorithm>
#include <cmath>
#include <vector>

#if defined(BT_USE_NEON) && defined(__aarch64__)

namespace
{

// The change of the velocity of a body
struct Body
{
  float32x4_t linear;
  float32x4_t angular;
};

struct Row
{
  float32x4_t normalA, crossA, normalB, crossB;
  float32x4_t linearA, angularA, linearB, angularB; // change of the velocities per impulse
  Body *a, *b;
  double inverse; // 1 / m_jacDiagABInv
  float applied, rhs, cfm, jacobian, lower, upper;
  float friction;
  int contact; // of a friction row: the row of its contact, else -1
  const btSolverConstraint *source;
};

// As btVector3::dot: (x + y) + z
inline float dot(float32x4_t a, float32x4_t b)
{
  const float32x4_t p = vmulq_f32(a, b);
  return vpadds_f32(vget_low_f32(p)) + vgetq_lane_f32(p, 2);
}

inline float32x4_t xyz(const btVector3 &v)
{
  return vsetq_lane_f32(0.0f, v.get128(), 3);
}

inline bool isOne(const btVector3 &v)
{
  return v.x() == 1.0f && v.y() == 1.0f && v.z() == 1.0f;
}

// One row, as gResolveSingleConstraintRowGeneric_scalar_reference. The fused
// operations are written out, because their rounding is part of the result.
inline float solve(Row &r)
{
  Body &a = *r.a;
  Body &b = *r.b;
  const float ofA = dot(r.normalA, a.linear) + dot(r.crossA, a.angular);
  const float ofB = dot(r.normalB, b.linear) + dot(r.crossB, b.angular);
  float impulse   = std::fma(-r.applied, r.cfm, r.rhs);
  impulse         = std::fma(-ofA, r.jacobian, impulse);
  impulse         = std::fma(-ofB, r.jacobian, impulse);
  const float sum = r.applied + impulse;
  if (sum < r.lower)
  {
    impulse   = r.lower - r.applied;
    r.applied = r.lower;
  }
  else if (sum > r.upper)
  {
    impulse   = r.upper - r.applied;
    r.applied = r.upper;
  }
  else
  {
    r.applied = sum;
  }
  // Not fused, as in btVector3
  a.linear  = vaddq_f32(a.linear, vmulq_n_f32(r.linearA, impulse));
  a.angular = vaddq_f32(a.angular, vmulq_n_f32(r.angularA, impulse));
  b.linear  = vaddq_f32(b.linear, vmulq_n_f32(r.linearB, impulse));
  b.angular = vaddq_f32(b.angular, vmulq_n_f32(r.angularB, impulse));
  const float residual = (float)((double)impulse * r.inverse);
  return residual * residual;
}

} // namespace

struct ConstraintSolver::Rows
{
  std::vector<Row> sorted;
  std::vector<Body> bodies; // those of Bullet, then one at rest for each row at a body that cannot move
  std::vector<const btSolverConstraint *> given;
  std::vector<int> level;   // of each given row
  std::vector<int> last;    // the highest level so far of each body
  std::vector<int> place;   // where the next row of a level goes, then where each given row went
};

ConstraintSolver::ConstraintSolver() : _rows(std::make_unique<Rows>()) { }

ConstraintSolver::~ConstraintSolver() = default;

// Returns false if there is something that only Bullet's own functions can do.
bool ConstraintSolver::__prepare(btTypedConstraint **constraints, int numConstraints, const btContactSolverInfo &info)
{
  const int other = SOLVER_RANDMIZE_ORDER | SOLVER_INTERLEAVE_CONTACT_AND_FRICTION_CONSTRAINTS;
  if ((info.m_solverMode & other) || m_tmpSolverContactRollingFrictionConstraintPool.size() > 0) return false;
  if (m_resolveSingleConstraintRowGeneric != getScalarConstraintRowSolverGeneric()) return false;
  if (m_resolveSingleConstraintRowLowerLimit != getScalarConstraintRowSolverLowerLimit()) return false;
  // This joint does something of its own in each iteration.
  for (int i = 0; i < numConstraints; i++)
    if (constraints[i]->getConstraintType() == CONETWIST_CONSTRAINT_TYPE) return false;

  const int joints   = m_tmpSolverNonContactConstraintPool.size();
  const int contacts = m_tmpSolverContactConstraintPool.size();
  const int friction = m_tmpSolverContactFrictionConstraintPool.size();
  const int all      = joints + contacts + friction;
  const int moving   = m_tmpSolverBodyPool.size();
  Rows &r            = *_rows;

  // In the order of Bullet
  r.given.resize(all);
  for (int i = 0; i < joints; i++)
  {
    r.given[i] = &m_tmpSolverNonContactConstraintPool[m_orderNonContactConstraintPool[i]];
    if (r.given[i]->m_overrideNumSolverIterations != info.m_numIterations) return false;
  }
  for (int i = 0; i < contacts; i++)
    r.given[joints + i] = &m_tmpSolverContactConstraintPool[m_orderTmpConstraintPool[i]];
  for (int i = 0; i < friction; i++)
    r.given[joints + contacts + i] = &m_tmpSolverContactFrictionConstraintPool[m_orderFrictionConstraintPool[i]];

  for (int i = 0; i < moving; i++)
  {
    const btSolverBody &b = m_tmpSolverBodyPool[i];
    if (!isOne(b.m_linearFactor) || !isOne(b.m_angularFactor)) return false;
  }

  // The level of a row is one above the highest of the rows before it at the same bodies.
  r.level.assign(all, 0);
  r.last.assign(moving, -1);
  r.place.assign(all + 1, 0);
  for (int i = 0; i < all; i++)
  {
    const btSolverConstraint &c = *r.given[i];
    if (c.m_jacDiagABInv == 0.0f) return false; // Bullet compares with a residual that is not a number then
    int level = 0;
    // A friction row needs the impulse of its contact. The contacts are in the order of their pool here.
    if (i >= joints + contacts) level = r.level[joints + c.m_frictionIndex] + 1;
    for (int id : {c.m_solverBodyIdA, c.m_solverBodyIdB})
      if (m_tmpSolverBodyPool[id].m_originalBody) level = std::max(level, r.last[id] + 1);
    for (int id : {c.m_solverBodyIdA, c.m_solverBodyIdB}) r.last[id] = level;
    r.level[i] = level;
    r.place[level + 1]++;
  }
  for (int i = 1; i <= all; i++) r.place[i] += r.place[i - 1];

  r.bodies.resize(moving + 2 * all);
  for (int i = 0; i < moving; i++)
  {
    btSolverBody &b = m_tmpSolverBodyPool[i];
    r.bodies[i] = {b.internalGetDeltaLinearVelocity().get128(), b.internalGetDeltaAngularVelocity().get128()};
  }
  int next = moving;
  const auto body = [&](int id) -> Body *
  {
    if (m_tmpSolverBodyPool[id].m_originalBody) return &r.bodies[id];
    // Its velocity never changes. A copy for each row keeps the rows from waiting for each other.
    r.bodies[next] = r.bodies[id];
    return &r.bodies[next++];
  };

  r.sorted.resize(all);
  for (int i = 0; i < all; i++)
  {
    const btSolverConstraint &c = *r.given[i];
    btSolverBody &a = m_tmpSolverBodyPool[c.m_solverBodyIdA];
    btSolverBody &b = m_tmpSolverBodyPool[c.m_solverBodyIdB];
    const float32x4_t none = vdupq_n_f32(0.0f);
    const int at = r.place[r.level[i]]++;
    r.level[i]   = at;
    Row &row     = r.sorted[at];
    row.normalA  = c.m_contactNormal1.get128();
    row.crossA   = c.m_relpos1CrossNormal.get128();
    row.normalB  = c.m_contactNormal2.get128();
    row.crossB   = c.m_relpos2CrossNormal.get128();
    row.linearA  = a.m_originalBody ? xyz(c.m_contactNormal1 * a.internalGetInvMass()) : none;
    row.linearB  = b.m_originalBody ? xyz(c.m_contactNormal2 * b.internalGetInvMass()) : none;
    row.angularA = a.m_originalBody ? xyz(c.m_angularComponentA) : none;
    row.angularB = b.m_originalBody ? xyz(c.m_angularComponentB) : none;
    row.a        = body(c.m_solverBodyIdA);
    row.b        = body(c.m_solverBodyIdB);
    row.inverse  = 1. / c.m_jacDiagABInv;
    row.applied  = c.m_appliedImpulse;
    row.rhs      = c.m_rhs;
    row.cfm      = c.m_cfm;
    row.jacobian = c.m_jacDiagABInv;
    row.lower    = c.m_lowerLimit;
    row.upper    = c.m_upperLimit;
    row.friction = c.m_friction;
    row.source   = &c;
    row.contact  = -1;
    if (i >= joints && i < joints + contacts) row.upper = INFINITY; // Bullet looks at the lower limit only
    if (i >= joints + contacts) row.contact = r.level[joints + c.m_frictionIndex];
  }
  return true;
}

btScalar ConstraintSolver::solveGroupCacheFriendlyIterations(btCollisionObject **bodies, int numBodies,
    btPersistentManifold **manifoldPtr, int numManifolds, btTypedConstraint **constraints,
    int numConstraints, const btContactSolverInfo &infoGlobal, btIDebugDraw *debugDrawer)
{
  if (!__prepare(constraints, numConstraints, infoGlobal))
    return btSequentialImpulseConstraintSolver::solveGroupCacheFriendlyIterations(bodies, numBodies, manifoldPtr,
        numManifolds, constraints, numConstraints, infoGlobal, debugDrawer);

  // Changes only values that the iterations below do not use.
  solveGroupCacheFriendlySplitImpulseIterations(bodies, numBodies, manifoldPtr, numManifolds, constraints,
      numConstraints, infoGlobal, debugDrawer);

  Rows &r        = *_rows;
  Row *const row = r.sorted.data();
  const int n    = (int)r.sorted.size();
  for (int i = 0; i < infoGlobal.m_numIterations; i++)
  {
    float residual = 0.0f;
    for (int j = 0; j < n; j++)
    {
      Row &c = row[j];
      if (c.contact >= 0)
      {
        const float pressure = row[c.contact].applied;
        if (!(pressure > 0.0f)) continue;
        c.lower = -(c.friction * pressure);
        c.upper = c.friction * pressure;
      }
      residual = btMax(residual, solve(c));
    }
    m_leastSquaresResidual = residual;
    if (residual <= infoGlobal.m_leastSquaresResidualThreshold) break;
  }

  for (int i = 0; i < m_tmpSolverBodyPool.size(); i++)
  {
    btSolverBody &b = m_tmpSolverBodyPool[i];
    b.internalGetDeltaLinearVelocity().set128(r.bodies[i].linear);
    b.internalGetDeltaAngularVelocity().set128(r.bodies[i].angular);
  }
  for (const Row &c : r.sorted) c.source->m_appliedImpulse = c.applied;
  return 0.f;
}

#else // Bullet as it is

struct ConstraintSolver::Rows { };

ConstraintSolver::ConstraintSolver() { }

ConstraintSolver::~ConstraintSolver() = default;

bool ConstraintSolver::__prepare(btTypedConstraint **, int, const btContactSolverInfo &)
{
  return false;
}

btScalar ConstraintSolver::solveGroupCacheFriendlyIterations(btCollisionObject **bodies, int numBodies,
    btPersistentManifold **manifoldPtr, int numManifolds, btTypedConstraint **constraints,
    int numConstraints, const btContactSolverInfo &infoGlobal, btIDebugDraw *debugDrawer)
{
  return btSequentialImpulseConstraintSolver::solveGroupCacheFriendlyIterations(bodies, numBodies, manifoldPtr,
      numManifolds, constraints, numConstraints, infoGlobal, debugDrawer);
}

#endif
