#pragma once
#include "../SharedVehicleTypes.h"

class Brakes
{
  public:
    Brakes();
    ~Brakes();

    void SetVehicleDefinition(const VehicleDefinition &definition);

    float CalculateBrakeTorque(int wheelIdx,
                               float brake,
                               bool handbrake,
                               float wheelRadius,
                               float wheelAngularVelocity);

  private:
    VehicleDefinition m_vehicle;
};