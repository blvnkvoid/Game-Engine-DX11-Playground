#include "TorqueManager.h"
#include "../Input/Input.h"

Input input;

static bool R2_Pressed = false;
static bool L2_Pressed = false;

float triggerThreshold = 0.9f;

#define clamp(val, low, high) ((val) < (low) ? (low) : ((val) > (high) ? (high) : (val)))

TorqueManager::TorqueManager()
{
}

void TorqueManager::SetVehicleDefinition(const VehicleDefinition &definition)
{
    m_vehicle = definition;
    m_engine = definition.engine;
    m_gearbox = definition.gearbox;
    m_engineBrakeTorque = definition.engineBrakeTorque;

    m_idleRPM = m_engine.idleRPM;
    m_maxRPM = m_engine.redlineRPM;
    m_maxTorque = m_engine.maxTorque;
    m_finalDrive = m_gearbox.finalDrive;
    m_currentRPM = m_idleRPM;

    for (int i = 0; i < 8; i++)
        m_gearRatios[i] = m_gearbox.gearRatios[i];
}

void TorqueManager::SetWheels(WheelInfo *wheels)
{
    m_wheels = wheels;
}

void TorqueManager::ApplyFrontLimitedSlipDifferential(
    float &frontLeftTorque,
    float &frontRightTorque,
    float deltaTime)
{
    float diffSpeed =
        m_wheels[0].angularVelocity -
        m_wheels[1].angularVelocity;

    float targetLockTorque = 0.0f;
    const float diffDeadzone = 3.0f;

    if (abs(diffSpeed) > diffDeadzone)
    {
        float effectiveDiffSpeed =
            diffSpeed -
            ((diffSpeed > 0.0f) ? diffDeadzone : -diffDeadzone);

        targetLockTorque =
            effectiveDiffSpeed * m_vehicle.lockStrength;
    }

    targetLockTorque = clamp(
        targetLockTorque,
        -m_vehicle.diffMaxLockTorque,
        m_vehicle.diffMaxLockTorque);

    float lockAlpha = 1.0f - exp(-18.0f * deltaTime);

    m_currentFrontLockTorque +=
        (targetLockTorque - m_currentFrontLockTorque) *
        lockAlpha;

    float loadL = m_wheels[0].normalLoad;
    float loadR = m_wheels[1].normalLoad;

    float loadSum = max(loadL + loadR, 1.0f);
    float loadBias = (loadR - loadL) / loadSum;

    float targetLoadBiasTorque =
        loadBias * m_vehicle.diffLoadBiasStrength;

    targetLoadBiasTorque = clamp(
        targetLoadBiasTorque,
        -m_vehicle.diffMaxLoadBiasTorque,
        m_vehicle.diffMaxLoadBiasTorque);

    float totalDiffTorque =
        m_currentFrontLockTorque + targetLoadBiasTorque;

    frontLeftTorque -= totalDiffTorque;
    frontRightTorque += totalDiffTorque;

    g_DebugTelemetry.diffSpeed = diffSpeed;
    g_DebugTelemetry.diffTargetTorque = targetLockTorque;
    g_DebugTelemetry.diffLockTorque[0] = m_currentFrontLockTorque;
    g_DebugTelemetry.diffLockTorque[1] = m_currentFrontLockTorque;
    g_DebugTelemetry.diffLoadBiasTorque = targetLoadBiasTorque;
    g_DebugTelemetry.diffTotalTorque = totalDiffTorque;
}

void TorqueManager::ApplyRearLimitedSlipDifferential(
    float &rearLeftTorque,
    float &rearRightTorque,
    float deltaTime)
{
    float diffSpeed =
        m_wheels[2].angularVelocity -
        m_wheels[3].angularVelocity;

    float targetLockTorque = 0.0f;
    const float diffDeadzone = 3.0f;

    if (abs(diffSpeed) > diffDeadzone)
    {
        float effectiveDiffSpeed =
            diffSpeed -
            ((diffSpeed > 0.0f) ? diffDeadzone : -diffDeadzone);

        targetLockTorque =
            effectiveDiffSpeed * m_vehicle.lockStrength;
    }

    targetLockTorque = clamp(
        targetLockTorque,
        -m_vehicle.diffMaxLockTorque,
        m_vehicle.diffMaxLockTorque);

    float lockAlpha = 1.0f - exp(-18.0f * deltaTime);

    m_currentRearLockTorque +=
        (targetLockTorque - m_currentRearLockTorque) *
        lockAlpha;

    float loadL = m_wheels[2].normalLoad;
    float loadR = m_wheels[3].normalLoad;

    float loadSum = max(loadL + loadR, 1.0f);
    float loadBias = (loadR - loadL) / loadSum;

    float targetLoadBiasTorque =
        loadBias * m_vehicle.diffLoadBiasStrength;

    targetLoadBiasTorque = clamp(
        targetLoadBiasTorque,
        -m_vehicle.diffMaxLoadBiasTorque,
        m_vehicle.diffMaxLoadBiasTorque);

    float totalDiffTorque =
        m_currentRearLockTorque + targetLoadBiasTorque;

    rearLeftTorque -= totalDiffTorque;
    rearRightTorque += totalDiffTorque;

    g_DebugTelemetry.diffSpeed = diffSpeed;
    g_DebugTelemetry.diffTargetTorque = targetLockTorque;
    g_DebugTelemetry.diffLockTorque[2] = m_currentRearLockTorque;
    g_DebugTelemetry.diffLockTorque[3] = m_currentRearLockTorque;
    g_DebugTelemetry.diffLoadBiasTorque = targetLoadBiasTorque;
    g_DebugTelemetry.diffTotalTorque = totalDiffTorque;
}

TorqueOutput TorqueManager::CalculateDriveTorque(
    float throttle,
    float deltaTime)
{
    float frontDrivenAngularVel =
        (abs(m_wheels[0].angularVelocity) +
         abs(m_wheels[1].angularVelocity)) *
        0.5f;

    float rearDrivenAngularVel =
        (abs(m_wheels[2].angularVelocity) +
         abs(m_wheels[3].angularVelocity)) *
        0.5f;

    float drivenWheelAngularVel =
        frontDrivenAngularVel * m_vehicle.frontTorqueDistribution +
        rearDrivenAngularVel * m_vehicle.rearTorqueDistribution;

    TorqueOutput torque =
        Update(throttle, drivenWheelAngularVel, deltaTime);

    float totalDriveTorque =
        torque.wheelTorque[2] + torque.wheelTorque[3];

    float frontAxleTorque =
        totalDriveTorque * m_vehicle.frontTorqueDistribution;

    float rearAxleTorque =
        totalDriveTorque * m_vehicle.rearTorqueDistribution;

    float frontLeftTorque = frontAxleTorque * 0.5f;
    float frontRightTorque = frontAxleTorque * 0.5f;

    float rearLeftTorque = rearAxleTorque * 0.5f;
    float rearRightTorque = rearAxleTorque * 0.5f;

    if (m_vehicle.frontTorqueDistribution > 0.0f)
    {
        ApplyFrontLimitedSlipDifferential(
            frontLeftTorque,
            frontRightTorque,
            deltaTime);
    }

    if (m_vehicle.rearTorqueDistribution > 0.0f)
    {
        ApplyRearLimitedSlipDifferential(
            rearLeftTorque,
            rearRightTorque,
            deltaTime);
    }

    torque.wheelTorque[0] = frontLeftTorque;
    torque.wheelTorque[1] = frontRightTorque;
    torque.wheelTorque[2] = rearLeftTorque;
    torque.wheelTorque[3] = rearRightTorque;

    return torque;
}

TorqueOutput TorqueManager::Update(float throttle, float drivenWheelAngularVel, float deltaTime)
{
    input.GetControllerState();
    ShiftUp();
    ShiftDown();

    const bool clutchHeld = Input::GetCurrentInputs().clutch;

    TorqueOutput out;
    float wheelAlpha = 1.0f - exp(-25.0f * deltaTime);
    m_filteredDrivenWheelAngularVel += (drivenWheelAngularVel - m_filteredDrivenWheelAngularVel) * wheelAlpha;

    float rawRPM = (m_filteredDrivenWheelAngularVel * m_gearRatios[m_currentGear] * m_finalDrive) * 60.0f / (2.0f * 3.14159f);
    float targetRPM = max(m_idleRPM, min(m_engine.limiterRPM, rawRPM));

    if (clutchHeld)
        targetRPM = m_idleRPM + throttle * (m_engine.limiterRPM - m_idleRPM);

    float rpmAlpha = 1.0f - exp(-18.0f * deltaTime);
    m_currentRPM += (targetRPM - m_currentRPM) * rpmAlpha;

    //float engineBrakeTorque = m_engineBrakeTorque * (m_currentRPM / m_engine.redlineRPM);
    float engineBrakeTorque = 0.0f;
    float engineTorque = GetTorqueAtRPM(m_currentRPM) * throttle - engineBrakeTorque * (1.0f - throttle);
    float limiterStart = m_engine.limiterRPM - 150.0f;

    if (m_currentRPM > limiterStart)
    {
        float over = (m_currentRPM - limiterStart) / 150.0f;
        over = max(0.0f, min(1.0f, over));
        engineTorque *= (1.0f - over);
    }

    float totalDriveTorque = clutchHeld ? 0.0f : engineTorque * m_gearRatios[m_currentGear] * m_finalDrive;

    out.wheelTorque[0] = 0.0f;
    out.wheelTorque[1] = 0.0f;
    out.wheelTorque[2] = totalDriveTorque * 0.5f;
    out.wheelTorque[3] = totalDriveTorque * 0.5f;

    out.engineRPM = m_currentRPM;
    out.currentGear = m_currentGear;
    out.driveTorque = totalDriveTorque;

    g_DebugTelemetry.rpm = m_currentRPM;
    g_DebugTelemetry.torque = engineTorque;

    return out;
}

void TorqueManager::ShiftUp()
{
    if (Input::GetCurrentInputs().shiftUp)
    {
        if (!R2_Pressed)
        {
            m_currentGear++;
            if (m_currentGear > 7)
                m_currentGear = 7;
            R2_Pressed = true;
        }
    }
    else
    {
        R2_Pressed = false;
    }
}

void TorqueManager::ShiftDown()
{
    if (Input::GetCurrentInputs().shiftDown)
    {
        if (!L2_Pressed)
        {
            m_currentGear--;
            if (m_currentGear < 0)
                m_currentGear = 0;
            L2_Pressed = true;
        }
    }
    else
    {
        L2_Pressed = false;
    }
}

float TorqueManager::GetTorqueAtRPM(float rpm)
{
    if (m_engine.torqueCurveCount <= 0)
        return m_maxTorque;

    if (rpm <= m_engine.torqueCurve[0].rpm)
        return m_maxTorque * m_engine.torqueCurve[0].torqueMultiplier;

    for (int i = 0; i < m_engine.torqueCurveCount - 1; i++)
    {
        auto a = m_engine.torqueCurve[i];
        auto b = m_engine.torqueCurve[i + 1];

        if (rpm <= b.rpm)
        {
            float t = (rpm - a.rpm) / (b.rpm - a.rpm);
            return m_maxTorque * (a.torqueMultiplier + t * (b.torqueMultiplier - a.torqueMultiplier));
        }
    }

    return m_maxTorque * m_engine.torqueCurve[m_engine.torqueCurveCount - 1].torqueMultiplier;
}

int TorqueManager::GetCurrentGear()
{
    g_DebugTelemetry.gear = m_currentGear - 1;
    return m_currentGear;
}
