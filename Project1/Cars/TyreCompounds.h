#pragma once
#include "../SharedVehicleTypes.h"
#include "../SharedTypes.h"

struct TyreCurveData
{
    float peakScale;
    float postPeakFalloff;
    float postPeakGrip;
};

struct TyreLongitudinalCurveData
{
    float peakSlip;
    float postPeakGrip;
};

struct TyreCompoundData
{
    float frictionCoeff;
    float longitudinalFrictionCoeff;

    float lateralBalanceBias;

    float loadSmoothing;
    float lateralRelaxationRate;
    float longitudinalRelaxationRate;
    float stiffness;

    TyreCurveData lateralCurve;
    TyreLongitudinalCurveData longitudinalCurve;
};

const TyreCompoundData &GetTyreCompoundData(TyreCompound compound);
void ApplyTyreCompound(TyreDefinition &tyre, TyreCompound compound);