#include "Wheel.h"
#include <cmath>

#define clamp(val, low, high) ((val) < (low) ? (low) : ((val) > (high) ? (high) : (val)))

Wheel::Wheel()
{
}

void Wheel::SetVehicleDefinition(
    const VehicleDefinition &definition)
{
    for (int i = 0; i < 4; i++)
    {
        m_wheels[i].localOffset = definition.wheelOffsets[i];

        if (i < 2)
        {
            m_wheels[i].wheelInertia =
                definition.frontTyres.frontWheelInertia;
        }
        else
        {
            m_wheels[i].wheelInertia =
                definition.rearTyres.rearWheelInertia;
        }
    }
}

void Wheel::UpdateWheel(int wheelIdx,
                        float wheelRadius,
                        float longitudinalForce,
                        float deltaTime)
{
    int i = wheelIdx;

    float wheelDir =
        (m_wheels[i].angularVelocity >= 0.0f) ? 1.0f : -1.0f;

    m_wheels[i].tireReactionTorque =
        m_wheels[i].isGrounded
            ? longitudinalForce * wheelRadius
            : 0.0f;

    float netTorque =
        m_wheels[i].driveTorque -
        m_wheels[i].brakeTorque -
        m_wheels[i].tireReactionTorque;

    float driveTorque = m_wheels[i].driveTorque;
    float tireReactionTorque = m_wheels[i].tireReactionTorque;

    m_wheels[i].angularAcceleration =
        netTorque / (m_wheels[i].wheelInertia * 2.0f);

    m_wheels[i].angularVelocity +=
        m_wheels[i].angularAcceleration * deltaTime;

    if (m_wheels[i].brakeTorque != 0.0f)
    {
        if (m_wheels[i].angularVelocity * wheelDir < 0.0f)
        {
            m_wheels[i].angularVelocity = 0.0f;
        }
    }

    if (m_wheels[i].isGrounded)
    {
        float wheelForwardSpeed =
            m_wheels[i].localVelocity.z();

        float roadAngularVel =
            wheelForwardSpeed / wheelRadius;

        const float couplingRate = 0.0f;

        const float couplingAlpha =
            1.0f - exp(-couplingRate * deltaTime);

        m_wheels[i].angularVelocity +=
            (roadAngularVel - m_wheels[i].angularVelocity) *
            couplingAlpha;
    }

    m_wheels[i].angularVelocity =
        clamp(m_wheels[i].angularVelocity, -500.0f, 500.0f);

    float roadAngularVelocity =
        m_wheels[i].localVelocity.z() / wheelRadius;

    g_DebugTelemetry.wheelAngularVelocity[i] =
        m_wheels[i].angularVelocity;

    g_DebugTelemetry.roadAngularVelocity[i] =
        roadAngularVelocity;

    g_DebugTelemetry.wheelNetTorque[i] = netTorque;

    g_DebugTelemetry.driveTorque[i] = driveTorque;

    g_DebugTelemetry.tireReactionTorque[i] =
        tireReactionTorque;

    g_DebugTelemetry.wheelAngularAcceleration[i] =
        m_wheels[i].angularAcceleration;
}

Wheel::~Wheel()
{
}