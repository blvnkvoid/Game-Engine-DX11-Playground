#pragma once
#include "../SharedTypes.h"
#include "../SharedVehicleTypes.h"

class TorqueManager {
public:
    TorqueManager();
    TorqueOutput Update(float throttle, float currentSpeed, float deltaTime);
    void ShiftUp();
    void ShiftDown();
    int GetCurrentGear();
    void SetVehicleDefinition(const VehicleDefinition& definition);
    void SetWheels(WheelInfo *wheels);
    TorqueOutput CalculateDriveTorque(float throttle, float deltaTime);

private:
    float m_maxTorque;
    float m_engineBrakeTorque = 0.0f;
    float m_idleRPM;
    float m_maxRPM;
    float m_gearRatios[8];
    float m_finalDrive=0.0f;
    int m_currentGear = 2;
    float m_currentRPM = 800.0f;
    float m_filteredDrivenWheelAngularVel = 0.0f;
    float GetTorqueAtRPM(float rpm);
    EngineDefinition  m_engine;
    GearboxDefinition  m_gearbox;
    WheelInfo *m_wheels = nullptr;

    VehicleDefinition m_vehicle;

    float m_currentFrontLockTorque = 0.0f;
    float m_currentRearLockTorque = 0.0f;

    void ApplyFrontLimitedSlipDifferential(
        float &frontLeftTorque,
        float &frontRightTorque,
        float deltaTime);

    void ApplyRearLimitedSlipDifferential(
        float &rearLeftTorque,
        float &rearRightTorque,
        float deltaTime);
};


