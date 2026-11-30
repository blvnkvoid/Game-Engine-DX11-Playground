#pragma once

#include <bullet/btBulletDynamicsCommon.h>

class PlanarCollisionWorld : public btDiscreteDynamicsWorld
{
  public:
    using btDiscreteDynamicsWorld::btDiscreteDynamicsWorld;

    void SetPlanarVehicle(btRigidBody *vehicle);

    void SetWheelGuard(
        int index,
        const btVector3 &center,
        btScalar radius,
        btScalar groundHeight);

    void solveConstraints(btContactSolverInfo &solverInfo) override;

  private:
    struct WheelGuard
    {
        btVector3 center = btVector3(0, 0, 0);
        btScalar radius = 0.0f;
        btScalar groundHeight = 0.0f;
        bool active = false;
    };

    btRigidBody *m_planarVehicle = nullptr;
    WheelGuard m_wheelGuards[4];
};
