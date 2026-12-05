#pragma once
#include "../SharedVehicleTypes.h"

class Steering
{
  public:
    Steering();
    ~Steering();

    void SetVehicleDefinition(const VehicleDefinition &definition);

    float CalculateSteering(float steeringInput,
                            float currentSpeed,
                            float deltaTime);

    float CalculateWheelSteering(int wheelIdx,
                                 float steeringValue);

    float GetSmoothedSteering() const
    {
        return smoothedSteering;
    }

  private:
    VehicleDefinition m_vehicle;
    float smoothedSteering = 0.0f;
};