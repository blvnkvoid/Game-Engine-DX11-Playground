#pragma once
#include "../SharedVehicleTypes.h"

class Wheel
{
  public:
    Wheel();
    ~Wheel();

    void SetVehicleDefinition(const VehicleDefinition &definition);

    WheelInfo *GetWheels()
    {
        return m_wheels;
    }

    btVector3 GetWheelLocalOffset(int i) const
    {
        return m_wheels[i].localOffset;
    }

    void UpdateWheel(int wheelIdx,
                     float wheelRadius,
                     float longitudinalForce,
                     float deltaTime);

  private:
    WheelInfo m_wheels[4];
};