#pragma once
#include "../SharedVehicleTypes.h"
#include "TorqueManager.h"
#include "Tyres.h"
#include <bullet/btBulletDynamicsCommon.h>

class Suspension
{
  public:
    Suspension();
    ~Suspension();
    void ProcessSuspensionData(int wheelIdx, WheelRayHit hitData);
    SuspensionResults CalculateSuspension(float deltaTime);
    void SetVehicleDefinition(const VehicleDefinition &definition);

    void SetPhysicsPointers(btRigidBody *body)
    {
        m_carBody = body;
    }

    void SetWheels(WheelInfo *wheels)
    {
        m_wheels = wheels;
    }

  private:

    
    btRigidBody *m_carBody;
    WheelInfo *m_wheels = nullptr;
    VehicleDefinition m_vehicle;
};