#include "Brakes.h"

Brakes::Brakes()
{
}

void Brakes::SetVehicleDefinition(
    const VehicleDefinition &definition)
{
    m_vehicle = definition;
}

float Brakes::CalculateBrakeTorque(int wheelIdx,
                                   float brake,
                                   bool handbrake,
                                   float wheelRadius,
                                   float wheelAngularVelocity)
{
    float axleBrakeBias = (wheelIdx < 2)
                              ? m_vehicle.brakeBiasFront
                              : m_vehicle.brakeBiasRear;

    float wheelDir =
        (wheelAngularVelocity >= 0.0f) ? 1.0f : -1.0f;

    float brakeTorque =
        brake * m_vehicle.brakeTorqueStrength *
        axleBrakeBias * wheelRadius;

    if (handbrake && wheelIdx >= 2)
    {
        brakeTorque += 3000.0f;
    }

    return brakeTorque * wheelDir;
}

Brakes::~Brakes()
{
}