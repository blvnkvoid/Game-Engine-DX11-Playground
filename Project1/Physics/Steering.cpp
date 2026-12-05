#include "Steering.h"
#include <cmath>

#define LERP(a, b, t) (a + t * (b - a))
#define clamp(val, low, high) ((val) < (low) ? (low) : ((val) > (high) ? (high) : (val)))

Steering::Steering()
{
}

void Steering::SetVehicleDefinition(
    const VehicleDefinition &definition)
{
    m_vehicle = definition;
}

float Steering::CalculateSteering(float steeringInput,
                                  float currentSpeed,
                                  float deltaTime)
{
    float speedKMH = currentSpeed;
    float lowSpeedAngle = m_vehicle.lowSpeedSteerAngle;
    float highSpeedAngle = m_vehicle.highSpeedSteerAngle;

    float speedNormalization =
        clamp(speedKMH / 250.0f, 0.0f, 1.0f);

    float currentMaxSteer =
        lowSpeedAngle +
        (speedNormalization * (highSpeedAngle - lowSpeedAngle));

    constexpr float lowSpeedSteerBoost = 0.33f;
    constexpr float lowSpeedSteerThreshold = 120.0f;

    constexpr float highSpeedSteerLimit = 0.10f;
    constexpr float highSpeedSteerStart = 200.0f;
    constexpr float highSpeedSteerThreshold = 300.0f;

    float lowSpeedFactor =
        1.0f - clamp(
                   speedKMH / lowSpeedSteerThreshold,
                   0.0f, 1.0f);

    float highSpeedFactor = clamp(
        (speedKMH - highSpeedSteerStart) /
            (highSpeedSteerThreshold - highSpeedSteerStart),
        0.0f, 1.0f);

    currentMaxSteer += lowSpeedSteerBoost * lowSpeedFactor;

    currentMaxSteer *=
        1.0f - highSpeedSteerLimit * highSpeedFactor;

    float speedFactor =
        clamp(speedKMH / 180.0f, 0.0f, 1.0f);

    float steerInSpeed = 7.0f - speedFactor * 1.5f;
    float returnSpeed = 7.0f - speedFactor * 1.5f;

    float steeringSmoothSpeed =
        (std::abs(steeringInput) < 0.1f)
            ? returnSpeed
            : steerInSpeed;

    float steeringAlpha =
        clamp(steeringSmoothSpeed * deltaTime, 0.0f, 1.0f);

    smoothedSteering =
        LERP(smoothedSteering, steeringInput, steeringAlpha);

    currentMaxSteer *= 0.5f;

    float steeringValue = smoothedSteering * currentMaxSteer;

    return steeringValue;
}

float Steering::CalculateWheelSteering(int wheelIdx,
                                       float steeringValue)
{
    float steeringAngle = 0.0f;

    if (wheelIdx < 2)
    {
        float ack = (steeringValue > 0)
                        ? (wheelIdx == 1 ? 1.12f : 0.92f)
                        : (wheelIdx == 0 ? 1.12f : 0.92f);

        steeringAngle = steeringValue * ack;
    }

    return steeringAngle;
}

Steering::~Steering()
{
}