#pragma once
#include "Steering.h"
#include "../SharedVehicleTypes.h"
#include <bullet/btBulletDynamicsCommon.h>

class Tire
{
  public:
    Tire();
    ~Tire();
    float Update(float verticalLoad, float slipAngle, float speed_kmh,
                 float localVx, float localVy, float &outTheta, float &outFrictionCoeff,
                 float &outVx, float &outVy, float camberDeg, int wheelIndex,
                 float slipRatio, float deltaTime, float roadForwardVel, float roadSideVel, float bodySlipAngle,
                 float bodySlipGrowthRate, float steeringAngle, float oppositeSlip);
    void SetTyreDefinition(const TyreDefinition &definition);
    float GetLongitudinalForce() const;
    // Read-only Tyres 3.0 parameterized lateral curve; no state changes. Signed slip angle in radians.
    static float SampleLateralCurve(TyreCompound compound, float slipAngle,
                                    float maxFriction, float effectiveStiffness);

  private:
    float m_smoothedLoad = 0.0f;
    float m_latForceBuffer = 0.0f;
    float m_longitudinalForce = 0.0f;
    float m_recoveryEnvelope = 0.0f;
    float m_recoveryForce = 0.0f;
    float m_longitudinalOutput = 0.0f; // Limited output, separate from relaxation state
    TyreDefinition m_tyre;
};

class Tyres
{
  public:
    Tyres();
    ~Tyres();

    void SetWheels(WheelInfo *wheels);
    void SetVehicleDefinition(const VehicleDefinition &definition);

    Tire &GetTyre(int wheelIdx)
    {
        return m_tyres[wheelIdx];
    }

    void SetSteering(Steering *steering)
    {
        m_steering = steering;
    }

    void SetPhysicsPointers(btRigidBody *body)
    {
        m_carBody = body;
    }

    void ResetBodySlipHistory();

    PhysicsAdvice CalculateFriction(
        float steeringInput,
        const btTransform &tr,
        float currentSpeed,
        float carMass,
        float throttle,
        float brake,
        float deltaTime);

    PhysicsAdvice CalculateLongitudinalForces(
        float throttle,
        float brake,
        const btTransform &tr,
        float deltaTime);

    float GetLongitudinalForce(int wheelIdx) const;

  private:
    WheelInfo *m_wheels = nullptr;
    VehicleDefinition m_vehicle;
    Tire m_tyres[4];
    Steering *m_steering = nullptr;
    btRigidBody *m_carBody = nullptr;

    float m_previousBodySlipAngle = 0.0f;
    float m_bodySlipGrowthRate = 0.0f;
    bool m_bodySlipHistoryValid = false;
};