#pragma warning(push)
#pragma warning(disable : 26451) // Arithmetic overflow (the one you just found)
#pragma warning(disable : 26495) // Uninitialized member variable
#pragma warning(disable : 26812) // Prefer 'enum class' over 'enum'
#pragma warning(disable : 4099)  // Type name first seen using 'class' now seen using 'struct'
#pragma warning(disable : 4244)  // Conversion from 'double' to 'btScalar', possible loss of data
#pragma warning(disable : 26439) // This kind of function may not throw. Declare it 'noexcept'
#include <bullet/btBulletDynamicsCommon.h>
#pragma warning(pop)
#include "Suspension.h"
#include "../Input/Input.h"
#include <Windows.h>
#include <cstdio>
#include "../Cars/TyreCompounds.h"
#include <cmath>

#define LERP(a, b, t) (a + t * (b - a))
#define clamp(val, low, high) ((val) < (low) ? (low) : ((val) > (high) ? (high) : (val)))

Suspension::Suspension()
{
}

void Suspension::SetVehicleDefinition(const VehicleDefinition &definition)
{
    m_vehicle = definition;


}

void Suspension::ProcessSuspensionData(int wheelIdx, WheelRayHit hitData)
{
    float droopExtension = 0.1f;
    if (hitData.isGrounded && hitData.hitDist <= (m_vehicle.suspensionRestLength + droopExtension))
    {
        float diff = m_vehicle.suspensionRestLength - hitData.hitDist;
        m_wheels[wheelIdx].worldPos = hitData.hitPointWorld;
        m_wheels[wheelIdx].localVelocity = hitData.wheelVelocity;
        m_wheels[wheelIdx].isGrounded = true;

        g_DebugTelemetry.diff[wheelIdx] = diff;
        float rawCompression = diff / m_vehicle.suspensionRestLength;
        m_wheels[wheelIdx].compression = clamp(rawCompression, 0.0f, 1.0f);
    }
    else
    {
        m_wheels[wheelIdx].isGrounded = false;
        m_wheels[wheelIdx].compression = 0.0f;
        g_DebugTelemetry.diff[wheelIdx] = 0.0f;
    }
}

SuspensionResults Suspension::CalculateSuspension(float deltaTime)
{
    SuspensionResults results;

    btTransform tr;
    m_carBody->getMotionState()->getWorldTransform(tr);
    btVector3 carUp = tr.getBasis().getColumn(1);
    constexpr float arbReferenceDisplacement = 0.10f;
    constexpr float arbNonlinearBlend = 0.50f;

    float frontDisplacement =
        (m_wheels[0].compression - m_wheels[1].compression) *
        m_vehicle.suspensionRestLength;

    float rearDisplacement =
        (m_wheels[2].compression - m_wheels[3].compression) *
        m_vehicle.suspensionRestLength;

    auto CalculateARBForce = [&](float displacement, float stiffness)
    {
        float linearForce =
            stiffness * displacement;

        float nonlinearForce =
            stiffness * displacement * abs(displacement) /
            arbReferenceDisplacement;

        return linearForce * (1.0f - arbNonlinearBlend) +
               nonlinearForce * arbNonlinearBlend;
    };

    float frontRollForce =
        CalculateARBForce(
            frontDisplacement,
            m_vehicle.frontARBStiffness);

    float rearRollForce =
        CalculateARBForce(
            rearDisplacement,
            m_vehicle.rearARBStiffness);

    for (int i = 0; i < 4; i++)
    {
        results.wheels[i].active = false;

        if (!m_wheels[i].isGrounded)
        {
            continue;
        }

        bool front = i < 2;

        btVector3 wheelWorldPos = tr * m_wheels[i].localOffset;
        btVector3 relPos = wheelWorldPos - tr.getOrigin();

        float springVel = ((m_wheels[i].compression - m_wheels[i].lastCompression) * m_vehicle.suspensionRestLength) / deltaTime;
        m_wheels[i].suspensionRelativeVelocity = springVel;

        float vel = m_wheels[i].suspensionRelativeVelocity;
        float absVel = abs(vel);
        float springRate = front ? m_vehicle.suspension.frontSpringRate : m_vehicle.suspension.rearSpringRate;

        constexpr float referenceRideHeight = 0.70f;

        float rideHeightStiffness = clamp(
            referenceRideHeight / max(m_vehicle.suspensionRestLength, 0.01f),
            0.50f, 2.00f);

        springRate *= rideHeightStiffness;

        constexpr float springProgression = 0.25f;
        constexpr float referenceCompression = 0.50f;

        float compression = m_wheels[i].compression;

        float compressionTravel =
            compression * m_vehicle.suspensionRestLength;

        float springForce =
            compressionTravel * springRate *
            (1.0f + springProgression *
                        (compression - 2.0f * referenceCompression));

        float stiffnessRatio =
            1.0f + 2.0f * springProgression *
                       (compression - referenceCompression);

        float progressiveDampingScale =
            sqrtf(max(stiffnessRatio, 0.01f));

        float currentDamping = 0.0f;

        if (vel > 0.0f)
        {
            float threshold = front ? m_vehicle.suspension.frontFastBumpThreshold : m_vehicle.suspension.rearFastBumpThreshold;
            currentDamping = front ? (absVel > threshold ? m_vehicle.suspension.frontFastBump : m_vehicle.suspension.frontSlowBump) : (absVel > threshold ? m_vehicle.suspension.rearFastBump : m_vehicle.suspension.rearSlowBump);
        }
        else
        {
            float threshold = front ? m_vehicle.suspension.frontFastReboundThreshold : m_vehicle.suspension.rearFastReboundThreshold;
            currentDamping = front ? (absVel > threshold ? m_vehicle.suspension.frontFastRebound : m_vehicle.suspension.frontRebound) : (absVel > threshold ? m_vehicle.suspension.rearFastRebound : m_vehicle.suspension.rearRebound);
        }

        float dampingForce =
            vel * currentDamping *
            m_vehicle.suspension.dampingScale *
            progressiveDampingScale * sqrtf(rideHeightStiffness);

        float arbForce = 0.0f;

        if (i == 0)
            arbForce = frontRollForce;
        if (i == 1)
            arbForce = -frontRollForce;
        if (i == 2)
            arbForce = rearRollForce;
        if (i == 3)
            arbForce = -rearRollForce;

        float bumpStopForce = 0.0f;

        if (m_wheels[i].compression > m_vehicle.suspension.bumpStopStart)
        {
            float extra = (m_wheels[i].compression - m_vehicle.suspension.bumpStopStart) * m_vehicle.suspensionRestLength;
            bumpStopForce = extra * m_vehicle.suspension.bumpStopRate;
        }

        float totalForceScalar = springForce + dampingForce + arbForce + bumpStopForce;

        if (totalForceScalar < 0.0f)
        {
            totalForceScalar = 0.0f;
        }

        m_wheels[i].suspensionForce = totalForceScalar;

        if (totalForceScalar > 0.0f)
        {
            btVector3 finalForce = carUp * totalForceScalar;

            results.wheels[i].force[0] = finalForce.x();
            results.wheels[i].force[1] = finalForce.y();
            results.wheels[i].force[2] = finalForce.z();

            results.wheels[i].offset[0] = relPos.x();
            results.wheels[i].offset[1] = relPos.y();
            results.wheels[i].offset[2] = relPos.z();
            results.wheels[i].active = true;
        }

        m_wheels[i].lastCompression = m_wheels[i].compression;
        g_DebugTelemetry.dampingForce[i] = dampingForce;
    }

    return results;
}

Suspension::~Suspension()
{
}