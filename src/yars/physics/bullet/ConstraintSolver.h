#ifndef __YARS_CONSTRAINT_SOLVER_H__
#define __YARS_CONSTRAINT_SOLVER_H__

#include <BulletDynamics/ConstraintSolver/btSequentialImpulseConstraintSolver.h>

#include <memory>

/**
 * Bullet's solver with the same results to the last bit, but faster.
 *
 * Bullet goes over the rows of all joints and contacts one after the other. Each
 * row reads the velocities of its two bodies and changes them, so a row has to
 * wait for the one before if they share a body, and the processor idles. Rows
 * without a common body do not influence each other, whatever their order. Here
 * they are sorted into levels: a row comes after all rows that Bullet solves
 * earlier and that share a body with it, and next to rows that are independent of
 * it, for example of other legs. What does not change during the iterations is
 * calculated once.
 *
 * The arithmetic is that of Bullet with NEON on Apple computers. Everywhere else,
 * and for the rare options that are not covered, Bullet's own functions are used.
 */
class ConstraintSolver : public btSequentialImpulseConstraintSolver
{
  public:
    ConstraintSolver();
    ~ConstraintSolver() override;

  protected:
    btScalar solveGroupCacheFriendlyIterations(btCollisionObject **bodies, int numBodies,
        btPersistentManifold **manifoldPtr, int numManifolds, btTypedConstraint **constraints,
        int numConstraints, const btContactSolverInfo &infoGlobal, btIDebugDraw *debugDrawer) override;

  private:
    struct Rows;
    std::unique_ptr<Rows> _rows;

    bool __prepare(btTypedConstraint **constraints, int numConstraints, const btContactSolverInfo &info);
};

#endif // __YARS_CONSTRAINT_SOLVER_H__
