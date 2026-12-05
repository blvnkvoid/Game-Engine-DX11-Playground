#include "Tyres.h"

#include "../Cars/TyreCompounds.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <Windows.h>

#define clamp(val, low, high) ((val) < (low) ? (low) : ((val) > (high) ? (high) : (val)))

// Tyres 6.0: original force curves and combined-slip pipeline;
// independent lateral and longitudinal relaxation rates.
namespace
{
constexpr float kReferenceLoad = 3000.0f;
constexpr float kStiffnessExponent = 1.00f;
constexpr float kMinimumRollingSpeed = 3.0f;
constexpr float kReferenceRollingSpeed = 20.0f;
constexpr float kMinimumRelaxationRate = 0.01f;
constexpr float kMaximumRelaxationRate = 80.0f;
constexpr float kMinLoadForContact = 10.0f;
constexpr float kCombinedSlipBlendStart = 0.82f;
constexpr float kRecoveryRateMultiplier = 1.12f;
constexpr float kReferenceWidth = 0.245f;

inline float Clamp(float x, float lo, float hi)
{
    return (std::max)(lo, (std::min)(x, hi));
}

inline float Approach(float state, float target, float rate, float dt)
{
    const float recovery = std::fabs(target) < std::fabs(state)
                               ? kRecoveryRateMultiplier
                               : 1.0f;
    const float alpha = 1.0f - std::exp(-rate * recovery * dt);
    return state + (target - state) * alpha;
}

inline float EvaluateLateralCurve(float absAngle, float maxFriction,
                                  float effectiveStiffness,
                                  const TyreCurveData &curve,
                                  float &outNormalizedAngle)
{
    const float scale = (std::max)(curve.peakScale, 0.001f);
    const float theta = effectiveStiffness * absAngle /
                        (3.0f * (std::max)(maxFriction, 1.0f) * scale);
    outNormalizedAngle = theta;

    if (theta < 1.0f)
    {
        return maxFriction * theta *
               (3.0f - 3.0f * theta + theta * theta);
    }

    const float slideGrip = Clamp(
        std::exp(-(std::max)(curve.postPeakFalloff, 0.0f) * (theta - 1.0f)),
        Clamp(curve.postPeakGrip, 0.0f, 1.0f), 1.0f);
    return maxFriction * slideGrip;
}
} // namespace

Tyres::Tyres() = default;
Tyres::~Tyres() = default;

void Tyres::SetWheels(WheelInfo *wheels)
{
    m_wheels = wheels;
}

float Tyres::GetLongitudinalForce(int wheelIdx) const
{
    return m_tyres[wheelIdx].GetLongitudinalForce();
}

void Tyres::SetVehicleDefinition(
    const VehicleDefinition &definition)
{
    m_vehicle = definition;

    const auto &frontCompound =
        GetTyreCompoundData(m_vehicle.frontTyres.tyreCompound);

    const float stiffnessBias = 0.0625f;

    m_vehicle.frontTyres.stiffness *=
        1.0f - stiffnessBias * m_vehicle.rearTorqueDistribution;

    m_vehicle.rearTyres.stiffness *=
        1.0f - stiffnessBias * m_vehicle.frontTorqueDistribution;

    m_vehicle.frontTyres.frictionCoeff =
        m_vehicle.frontTyres.frictionCoeff *
        m_vehicle.frontGripModifier *
        (1.0f - frontCompound.lateralBalanceBias *
                    m_vehicle.understeerModifier);

    m_vehicle.frontTyres.longitudinalfrictionCoeff =
        m_vehicle.frontTyres.longitudinalfrictionCoeff *
        m_vehicle.frontGripModifier;

    m_vehicle.rearTyres.frictionCoeff =
        m_vehicle.rearTyres.frictionCoeff *
        m_vehicle.rearGripModifier;

    m_vehicle.rearTyres.longitudinalfrictionCoeff =
        m_vehicle.rearTyres.longitudinalfrictionCoeff *
        m_vehicle.rearGripModifier;

    for (int i = 0; i < 4; i++)
    {
        if (i < 2)
        {
            m_tyres[i].SetTyreDefinition(m_vehicle.frontTyres);
        }
        else
        {
            m_tyres[i].SetTyreDefinition(m_vehicle.rearTyres);
        }
    }

    ResetBodySlipHistory();
}

float Tire::SampleLateralCurve(TyreCompound compound, float slipAngle,
                               float maxFriction, float effectiveStiffness)
{
    if (maxFriction <= 0.0f || effectiveStiffness <= 0.0f)
        return 0.0f;
    float normalizedAngle = 0.0f;
    const auto &curve = GetTyreCompoundData(compound).lateralCurve;
    const float magnitude = EvaluateLateralCurve(std::fabs(slipAngle),
                                                 maxFriction, effectiveStiffness, curve, normalizedAngle);
    return slipAngle > 0.0f ? -magnitude : magnitude;
}

Tire::Tire() = default;
Tire::~Tire() = default;

void Tire::SetTyreDefinition(const TyreDefinition &definition)
{
    m_tyre = definition;
}

float Tire::Update(float verticalLoad, float slipAngle, float speed_kmh,
                   float localVx, float localVy, float &outTheta, float &outFrictionCoeff,
                   float &outVx, float &outVy, float camberDeg, int wheelIndex,
                   float slipRatio, float deltaTime, float roadForwardVel, float roadSideVel, float /*bodySlipAngle*/,
                   float /*bodySlipGrowthRate*/, float /*steeringAngle*/, float oppositeSlip)
{
    static unsigned long long tyreDebugTick = 0;
    if (wheelIndex == 0)
        ++tyreDebugTick;
    const bool tyreDebug = speed_kmh > 100.0f && (tyreDebugTick % 12ULL == 0ULL);

    const float Fz = (std::max)(verticalLoad, 0.0f);
    m_smoothedLoad = Fz;
    outTheta = 0.0f;
    outFrictionCoeff = m_tyre.frictionCoeff;
    outVx = localVx;
    outVy = localVy;

    if (Fz < kMinLoadForContact)
    {
        m_latForceBuffer = 0.0f;
        m_longitudinalForce = 0.0f;
        m_longitudinalOutput = 0.0f;
        g_DebugTelemetry.lateralTargetForce[wheelIndex] = 0.0f;
        g_DebugTelemetry.lateralRelaxedForce[wheelIndex] = 0.0f;
        g_DebugTelemetry.tyreSideStiffness[wheelIndex] = 0.0f;
        g_DebugTelemetry.maxFriction[wheelIndex] = 0.0f;
        g_DebugTelemetry.tyreSlipAngle[wheelIndex] = slipAngle;
        g_DebugTelemetry.tyrePeakSlipAngle[wheelIndex] = 0.0f;
        g_DebugTelemetry.tyreFreeLateralForce[wheelIndex] = 0.0f;
        g_DebugTelemetry.tyreCompoundId[wheelIndex] = static_cast<int>(m_tyre.tyreCompound);
        g_DebugTelemetry.tyreCurveValid[wheelIndex] = 0;
        return 0.0f;
    }

    const auto &compoundData =
        GetTyreCompoundData(m_tyre.tyreCompound);

    const float mu = m_tyre.frictionCoeff;
    const float longitudinalMu = compoundData.longitudinalFrictionCoeff;
    const float widthFactor = kReferenceWidth / m_tyre.tyreWidth;

    const float loadRatio = Clamp(
        (Fz / kReferenceLoad) * widthFactor,
        0.35f, 2.5f);
    const float loadSensitiveMu = Clamp(
        mu * (1.0f - 0.16f * (loadRatio - 1.0f)), mu * 0.72f, mu * 1.08f);
    const float camberEffect = Clamp(
        1.0f + std::fabs(camberDeg) * m_tyre.camberGripStrength, 1.0f, 1.10f);
    const float maxFriction = (std::max)(0.0f, loadSensitiveMu * Fz * camberEffect);
    const float loadSensitiveLongitudinalMu = Clamp(
        longitudinalMu * (1.0f - 0.16f * (loadRatio - 1.0f)),
        longitudinalMu * 0.72f,
        longitudinalMu * 1.08f);

    const float maxLongitudinalFriction = (std::max)(0.0f, loadSensitiveLongitudinalMu * Fz * camberEffect);
    // Front Stiffness 1.0: static, vehicle-gated slip prevention.
    constexpr float frontStiffnessScale = 0.25f;
    const float stiffnessMultiplier = oppositeSlip > 0.0f && wheelIndex < 2
                                          ? 1.0f
                                          : 1.0f;
    const float effectiveStiffness = m_tyre.stiffness *
                                     std::pow(Fz / kReferenceLoad, kStiffnessExponent) * stiffnessMultiplier;

    const TyreCurveData &curve =
        GetTyreCompoundData(m_tyre.tyreCompound).lateralCurve;

    float theta = 0.0f;
    const float lateralMagnitude = EvaluateLateralCurve(
        std::fabs(slipAngle), maxFriction, effectiveStiffness, curve, theta);
    float freeLateral = slipAngle > 0.0f ? -lateralMagnitude : lateralMagnitude;

    const TyreLongitudinalCurveData &longCurve =
        GetTyreCompoundData(m_tyre.tyreCompound).longitudinalCurve;

    const float absSlip = std::fabs(slipRatio);
    const float peakSlip = (std::max)(longCurve.peakSlip, 0.001f);
    const float postPeakGrip = Clamp(longCurve.postPeakGrip, 0.0f, 1.0f);

    float longitudinalGrip = 0.0f;

    if (absSlip < peakSlip)
    {
        const float t = absSlip / peakSlip;
        // Smooth rise: zero slope at the peak.
        longitudinalGrip = t * (2.0f - t);
    }
    else
    {
        // Smooth decay: zero slope at the peak.
        const float t = (absSlip - peakSlip) / peakSlip;
        longitudinalGrip =
            postPeakGrip +
            (1.0f - postPeakGrip) *
                std::exp(-t * t);
    }

    float freeLongitudinal =
        std::copysign(longitudinalGrip * maxLongitudinalFriction, slipRatio);

    // Tyre Scrub 1.0
    constexpr float scrubStartAngle = 0.05f;
    constexpr float scrubFullAngle = 0.25f;
    constexpr float scrubStrength = 0.15f;
    constexpr float scrubReferenceSpeed = 5.0f;

    float scrubFactor = Clamp(
        (std::fabs(slipAngle) - scrubStartAngle) /
            (scrubFullAngle - scrubStartAngle),
        0.0f, 1.0f);

    scrubFactor *= scrubFactor;

    const float scrubSpeedFactor =
        1.0f - std::exp(
                   -std::fabs(roadSideVel) / scrubReferenceSpeed);

    const float scrubForce =
        maxFriction *
        scrubFactor *
        scrubStrength *
        scrubSpeedFactor;

    const float travelSpeed =
        std::hypot(roadForwardVel, roadSideVel);

    if (travelSpeed > 0.001f)
    {
        freeLongitudinal -= scrubForce * roadForwardVel / travelSpeed;

        freeLateral -= scrubForce * roadSideVel / travelSpeed;
    }

    const float lateralUtilization =
        freeLateral / (std::max)(maxFriction, 1.0f);

    const float longitudinalUtilization =
        freeLongitudinal / (std::max)(maxLongitudinalFriction, 1.0f);

    const float utilization =
        std::hypot(lateralUtilization, longitudinalUtilization);
    float coupledScale = 1.0f;
    float blend = 0.0f;
    if (utilization > kCombinedSlipBlendStart)
    {
        if (utilization >= 1.0f)
        {
            coupledScale = 1.0f / utilization;
            blend = 1.0f;
        }
        else
        {
            const float t = (utilization - kCombinedSlipBlendStart) /
                            (1.0f - kCombinedSlipBlendStart);
            const float dip = 0.035f * std::pow(std::sin(3.14159265f * t), 2.0f);
            const float softenedUtilization = utilization - dip;
            coupledScale = softenedUtilization / utilization;
            blend = t;
        }
    }
    const float targetLateral = freeLateral * coupledScale;
    //const float targetLateral = freeLateral;
    const float targetLongitudinal = freeLongitudinal * coupledScale;

    // Dynamic tyre relaxation.
    constexpr float relaxationLoadSensitivity = 0.30f;

    const float rollingSpeed = std::fabs(localVx);

    const float speedScale =
        (std::max)(rollingSpeed, kMinimumRollingSpeed) /
        kReferenceRollingSpeed;

    const float relaxationLoadRatio = Clamp(
        Fz / kReferenceLoad, 0.35f, 2.5f);

    // Relative relaxation length under vertical load.
    const float loadedRelaxation =
        1.0f + relaxationLoadSensitivity *
                   (relaxationLoadRatio - 1.0f);

    // Gradually return to the baseline near saturation.
    const float relaxationBlend =
        Clamp(utilization, 0.0f, 1.0f);

    const float dynamicRelaxation =
        loadedRelaxation +
        (1.0f - loadedRelaxation) * relaxationBlend;

    const float lateralRate = Clamp(
        m_tyre.lateralRelaxationRate *
            speedScale / dynamicRelaxation,
        kMinimumRelaxationRate, kMaximumRelaxationRate);

    const float longitudinalRate = Clamp(
        m_tyre.longitudinalRelaxationRate *
            speedScale / dynamicRelaxation,
        kMinimumRelaxationRate, kMaximumRelaxationRate);
    const float dt = (std::max)(deltaTime, 0.0f);

    const float relaxedLateral =
        Approach(m_latForceBuffer, targetLateral, lateralRate, dt);

    if (m_tyre.lateralForceRateLimit > 0.0f)
    {
        const float maxDelta = m_tyre.lateralForceRateLimit * dt;

        const float delta = Clamp(
            relaxedLateral - m_latForceBuffer,
            -maxDelta,
            maxDelta);

        m_latForceBuffer += delta;
    }
    else
    {
        m_latForceBuffer = relaxedLateral;
    }
    m_longitudinalForce = Approach(m_longitudinalForce, targetLongitudinal, longitudinalRate, dt);

    float lateralForce = m_latForceBuffer;
    float longitudinalForce = m_longitudinalForce;

    const float outputUtilization = std::hypot(
        lateralForce / (std::max)(maxFriction, 1.0f),
        longitudinalForce / (std::max)(maxLongitudinalFriction, 1.0f));

    float outputScale = 1.0f;

    if (outputUtilization > 1.0f)
    {
        outputScale = 1.0f / outputUtilization;

        // #DecombinedSlip™
        // longitudinalForce *= outputScale;

        // Combined slip
        lateralForce *= outputScale;
        longitudinalForce *= outputScale;
    }

    m_longitudinalOutput = longitudinalForce;

    g_DebugTelemetry.lateralTargetForce[wheelIndex] = targetLateral;
    g_DebugTelemetry.lateralRelaxedForce[wheelIndex] = lateralForce;
    g_DebugTelemetry.tyreSideStiffness[wheelIndex] = effectiveStiffness;
    g_DebugTelemetry.maxFriction[wheelIndex] = maxFriction;
    // Peak theta=1 from the original Tyres 3.0 equation.
    const float safeForce = (std::max)(maxFriction, 1.0f);
    const float safeStiffness = (std::max)(effectiveStiffness, 1.0f);
    g_DebugTelemetry.tyreSlipAngle[wheelIndex] = slipAngle;
    g_DebugTelemetry.tyrePeakSlipAngle[wheelIndex] =
        3.0f * safeForce * (std::max)(curve.peakScale, 0.001f) / safeStiffness;
    g_DebugTelemetry.tyreFreeLateralForce[wheelIndex] = freeLateral;
    g_DebugTelemetry.tyreCompoundId[wheelIndex] = static_cast<int>(m_tyre.tyreCompound);
    g_DebugTelemetry.tyreCurveValid[wheelIndex] = 1;
    outTheta = theta;

    if (tyreDebug)
    {
        char dbg[768];
        snprintf(dbg, sizeof(dbg),
                 "[PZ4][TYRE][W%d] v=%.1f Fz=%.2f muEff=%.4f maxF=%.2f "
                 "slipA=%.7f slipR=%.5f peakX=%.5f freeLat=%.2f freeLong=%.2f "
                 "util=%.3f blend=%.3f targetLat=%.2f targetLong=%.2f "
                 "latState=%.2f longState=%.2f latOUT=%.2f longOUT=%.2f "
                 "outputScale=%.4f latRate=%.3f longRate=%.3f\n",
                 wheelIndex, speed_kmh, Fz, loadSensitiveMu, maxFriction,
                 slipAngle, slipRatio, theta, freeLateral, freeLongitudinal,
                 utilization, blend, targetLateral, targetLongitudinal,
                 m_latForceBuffer, m_longitudinalForce,
                 lateralForce, longitudinalForce, outputScale, lateralRate, longitudinalRate);
        OutputDebugStringA(dbg);
    }
    return lateralForce;
}

float Tire::GetLongitudinalForce() const
{
    return m_longitudinalOutput;
}


PhysicsAdvice Tyres::CalculateFriction(float steeringInput, const btTransform &tr, float currentSpeed, float carMass, float throttle, float brake, float deltaTime)
{
    PhysicsAdvice advice;

    static unsigned long long handlingDebugTick = 0;
    ++handlingDebugTick;
    const bool handlingDebug = currentSpeed > 100.0f && (handlingDebugTick % 12ULL == 0ULL);

    btVector3 worldVel = m_carBody->getLinearVelocity();
    btVector3 carRight = tr.getBasis().getColumn(0);
    btVector3 carUp = tr.getBasis().getColumn(1);
    btVector3 carForward = tr.getBasis().getColumn(2);

    float speedKMH = currentSpeed;

    float steeringValue =
        m_steering->CalculateSteering(
            steeringInput, currentSpeed, deltaTime);

    float totalLatForce = 0.0f;
    float totalLongForce = 0.0f;

    for (int i = 0; i < 4; i++)
    {
        totalLatForce += m_wheels[i].lateralForce;
        totalLongForce += m_wheels[i].longitudinalForce;
    }

    float lateralG = totalLatForce / (m_vehicle.mass * 9.81f);
    float longitudinalG = totalLongForce / (m_vehicle.mass * 9.81f);
    float bodySideVel = worldVel.dot(carRight);
    float bodyForwardVel = worldVel.dot(carForward);
    float bodySlipAngle = 0.0f;

    if (abs(bodyForwardVel) > 0.5f)
    {
        bodySlipAngle = atan2(bodySideVel, abs(bodyForwardVel));
    }

    // Body Slip Dynamics 1.0
    constexpr float bodySlipResponseRate = 15.0f;
    constexpr float minimumBodySlipSpeed = 3.0f;

    float planarSpeed = std::hypot(bodyForwardVel, bodySideVel);

    if (planarSpeed > minimumBodySlipSpeed &&
        std::fabs(bodyForwardVel) > 0.5f &&
        deltaTime > 0.0f)
    {
        if (m_bodySlipHistoryValid)
        {
            float rawGrowthRate =
                (std::fabs(bodySlipAngle) -
                 std::fabs(m_previousBodySlipAngle)) /
                deltaTime;

            float growthAlpha =
                1.0f - std::exp(-bodySlipResponseRate * deltaTime);

            m_bodySlipGrowthRate +=
                (rawGrowthRate - m_bodySlipGrowthRate) * growthAlpha;
        }
        else
        {
            m_bodySlipGrowthRate = 0.0f;
            m_bodySlipHistoryValid = true;
        }

        m_previousBodySlipAngle = bodySlipAngle;
    }
    else
    {
        m_previousBodySlipAngle = 0.0f;
        m_bodySlipGrowthRate = 0.0f;
        m_bodySlipHistoryValid = false;
    }

    float speed = worldVel.length();
    float rearWeightDistribution = 1.0f - m_vehicle.frontWeightDistribution;
    float staticFrontLoad = m_vehicle.mass * 9.81f * m_vehicle.frontWeightDistribution * 0.5f;
    float staticRearLoad = m_vehicle.mass * 9.81f * rearWeightDistribution * 0.5f;
    constexpr float airDensity = 1.225f;
    float dynamicPressure = 0.5f * airDensity * speed * speed;
    constexpr float referenceRideHeight = 0.70f;
    constexpr float rideHeightSensitivity = 0.75f;

    float rideHeightDelta =
        referenceRideHeight - m_vehicle.suspensionRestLength;

    float aeroEfficiency = clamp(
        1.0f + rideHeightDelta * rideHeightSensitivity,
        0.50f, 1.25f);

    float frontDownforce =
        dynamicPressure * m_vehicle.frontDownforceCoeff * aeroEfficiency;

    float rearDownforce =
        dynamicPressure * m_vehicle.rearDownforceCoeff * aeroEfficiency;
    float frontAeroPerWheel = frontDownforce * 0.5f;
    float rearAeroPerWheel = rearDownforce * 0.5f;

    float loadResponseRate = m_vehicle.loadResponseRate;
    float loadAlpha = 1.0f - exp(-loadResponseRate * deltaTime);

    float dynamicLoadDelta[4] = {};
    float averageDynamicLoad = 0.0f;
    bool allWheelsGrounded = true;

    for (int i = 0; i < 4; i++)
    {
        float springLoad = max(0.0f, m_wheels[i].suspensionForce);
        float baseLoad = (i < 2) ? staticFrontLoad : staticRearLoad;

        dynamicLoadDelta[i] = springLoad - baseLoad;
        averageDynamicLoad += dynamicLoadDelta[i];

        if (!m_wheels[i].isGrounded)
            allWheelsGrounded = false;
    }

    averageDynamicLoad *= 0.25f;

    float rideHeightLoadTransfer = clamp(
        m_vehicle.suspensionRestLength / referenceRideHeight,
        0.50f, 2.00f);

    for (int i = 0; i < 4; i++)
    {
        advice.friction[i].active = false;

        if (!m_wheels[i].isGrounded)
        {
            m_wheels[i].lastCompression = 0.0f;
            m_wheels[i].suspensionForce = 0.0f;
            continue;
        }

        float springLoad = max(0.0f, m_wheels[i].suspensionForce);
        float baseLoad = (i < 2) ? staticFrontLoad : staticRearLoad;
        float aeroLoad = (i < 2) ? frontAeroPerWheel : rearAeroPerWheel;

        float dynamicDelta = springLoad - baseLoad;

        if (allWheelsGrounded)
        {
            float redistribution = dynamicDelta - averageDynamicLoad;

            dynamicDelta = averageDynamicLoad +
                           redistribution * rideHeightLoadTransfer;
        }

        float rawLoad = baseLoad + aeroLoad + dynamicDelta * m_vehicle.loadTransferStrength;
        float effectiveLoad = clamp(rawLoad, 0.0f, 45000.0f);

        m_wheels[i].smoothedNormalLoad += (effectiveLoad - m_wheels[i].smoothedNormalLoad) * loadAlpha;
        float tyreLoad = m_wheels[i].smoothedNormalLoad;

        float steeringAngle = m_steering->CalculateWheelSteering(i, steeringValue);

        float localSideVel = m_wheels[i].localVelocity.x();
        float localForwardVel = m_wheels[i].localVelocity.z();
        float currentVx = localForwardVel;
        float currentVy = localSideVel;

        float cosA = cos(steeringAngle);
        float sinA = sin(steeringAngle);
        float tireSlipVel = (localSideVel * cosA) - (localForwardVel * sinA);
        float tireForwardVel = (localSideVel * sinA) + (localForwardVel * cosA);

        float wheelRadius = (i < 2) ? m_vehicle.frontTyres.wheelRadius : m_vehicle.rearTyres.wheelRadius;
        float wheelLinearSpeed = m_wheels[i].angularVelocity * wheelRadius;
        float roadSpeed = tireForwardVel;
        float slipRatio = (wheelLinearSpeed - roadSpeed) / max(abs(roadSpeed), 1.0f);

        float slipAngle = 0.0f;

        if (abs(tireForwardVel) > 0.5f)
        {
            float slipDenom = max(abs(tireForwardVel), 8.0f);
            slipAngle = atan2(tireSlipVel, slipDenom);
        }

        float compressionTravel = m_wheels[i].compression * m_vehicle.suspensionRestLength;
        float camberDeg = (i < 2) ? m_vehicle.frontTyres.staticCamber : m_vehicle.rearTyres.staticCamber;
        float camberGain = (i < 2) ? m_vehicle.frontTyres.CamberGain : m_vehicle.rearTyres.CamberGain;

        camberDeg += compressionTravel * camberGain;

        float currentWheelTheta = 0.0f;
        float currentWheelMu = 0.0f;
        float telemetryVx = 0.0f;
        float telemetryVy = 0.0f;

        float oppositeSlip = m_vehicle.OppositeSlip;

        float frictionForceScalar = m_tyres[i].Update(tyreLoad, slipAngle, speedKMH, currentVx, currentVy, currentWheelTheta, currentWheelMu, telemetryVx, telemetryVy, camberDeg, i, slipRatio, deltaTime, tireForwardVel,
                                                               tireSlipVel, bodySlipAngle, m_bodySlipGrowthRate, steeringAngle, oppositeSlip);

        m_wheels[i].lateralForce = frictionForceScalar;

        btVector3 wheelRightDir = carRight;

        if (abs(steeringAngle) > 0.0001f)
        {
            wheelRightDir = btMatrix3x3(btQuaternion(carUp, steeringAngle)) * carRight;
        }

        advice.friction[i].force = wheelRightDir * frictionForceScalar;
        advice.friction[i].offset = tr.getBasis() * m_wheels[i].localOffset;
        advice.friction[i].active = true;

        if (handlingDebug)
        {
            const btVector3 localF = tr.getBasis().transpose() * advice.friction[i].force;
            const btVector3 localP = tr.getBasis().transpose() * advice.friction[i].offset;
            const btVector3 localT = localP.cross(localF);
            char dbg[650];
            snprintf(dbg, sizeof(dbg),
                     "[PZ][HAND][W%d] v=%.1f steerInput=%.6f steerSmooth=%.6f wheelAngle=%.7f "
                     "wheelVelSide=%.5f wheelVelFwd=%.5f slipA=%.7f slipR=%.5f "
                     "Fz=%.2f latForce=%.3f pLocal=(%.4f,%.4f,%.4f) "
                     "fLocal=(%.3f,%.3f,%.3f) yawTorqueLocal=%.3f\n",
                     i, currentSpeed, steeringInput, m_steering->GetSmoothedSteering(), steeringAngle,
                     localSideVel, localForwardVel, slipAngle, slipRatio,
                     tyreLoad, frictionForceScalar, localP.x(), localP.y(), localP.z(),
                     localF.x(), localF.y(), localF.z(), localT.y());
            OutputDebugStringA(dbg);
        }

        constexpr float RAD_TO_DEG = 180.0f / 3.14159265359f;
        float yawRateDeg = m_carBody->getAngularVelocity().y() * RAD_TO_DEG;
        float bodySlipDeg = bodySlipAngle * 57.2958f;
        float gAlpha = 1.0f - exp(-12.0f * deltaTime);

        m_wheels[i].slipRatio = slipRatio;
        m_wheels[i].normalLoad = tyreLoad;
        g_DebugTelemetry.camberCompression[i] = compressionTravel;
        g_DebugTelemetry.camberDeg[i] = camberDeg;
        g_DebugTelemetry.bodySideVel[i] = bodySideVel;
        g_DebugTelemetry.bodyForwardVel[i] = bodyForwardVel;
        g_DebugTelemetry.bodySlipAngle[i] = bodySlipDeg;
        g_DebugTelemetry.localForwardVel[i] = localForwardVel;
        g_DebugTelemetry.localSideVel[i] = localSideVel;
        g_DebugTelemetry.slip[i] = slipAngle;
        g_DebugTelemetry.frictionForce[i] = frictionForceScalar;
        g_DebugTelemetry.compression[i] = m_wheels[i].compression;
        g_DebugTelemetry.wheelLoad[i] = effectiveLoad;
        g_DebugTelemetry.wheelLoadSmoothed[i] = tyreLoad;
        g_DebugTelemetry.steeringAngle[i] = steeringAngle;
        g_DebugTelemetry.lateralForce[i] = frictionForceScalar;
        g_DebugTelemetry.tyreTheta[i] = currentWheelTheta;
        g_DebugTelemetry.surfaceMu[i] = currentWheelMu;
        g_DebugTelemetry.wheelVx[i] = telemetryVx;
        g_DebugTelemetry.wheelVy[i] = telemetryVy;
        g_DebugTelemetry.slipRatio[i] = slipRatio;
        g_DebugTelemetry.mass = m_vehicle.mass;
        g_DebugTelemetry.yawRate = yawRateDeg;
        g_DebugTelemetry.lateralG += (lateralG - g_DebugTelemetry.lateralG) * gAlpha;
        g_DebugTelemetry.longitudinalG += (longitudinalG - g_DebugTelemetry.longitudinalG) * gAlpha;
    }

    return advice;
}

PhysicsAdvice Tyres::CalculateLongitudinalForces(
    float throttle,
    float brake,
    const btTransform &tr,
    float deltaTime)
{
    PhysicsAdvice advice;

    btVector3 carForward = tr.getBasis().getColumn(2);

    for (int i = 0; i < 4; i++)
    {
        advice.friction[i].active = false;

        if (!m_wheels[i].isGrounded)
        {
            continue;
        }

        float wheelRadius = (i < 2)
                                ? m_vehicle.frontTyres.wheelRadius
                                : m_vehicle.rearTyres.wheelRadius;

        float slipResponseRate = m_vehicle.slipResponseRate;
        float slipAlpha = 1.0f - exp(-slipResponseRate * deltaTime);

        m_wheels[i].filteredSlipRatio +=
            (m_wheels[i].slipRatio -
             m_wheels[i].filteredSlipRatio) *
            slipAlpha;

        float drivingForce = m_tyres[i].GetLongitudinalForce();
        float totalForce = drivingForce;

        m_wheels[i].longitudinalForce = totalForce;

        advice.friction[i].force = carForward * totalForce;
        advice.friction[i].offset =
            tr.getBasis() * m_wheels[i].localOffset;

        advice.friction[i].active = true;

        g_DebugTelemetry.drivingForce[i] = drivingForce;
        g_DebugTelemetry.longitudinalForce[i] = totalForce;
        g_DebugTelemetry.wheelTorque[i] = m_wheels[i].driveTorque;
        g_DebugTelemetry.throttle = throttle;
        g_DebugTelemetry.brake = brake;
    }

    return advice;
}

void Tyres::ResetBodySlipHistory()
{
    m_previousBodySlipAngle = 0.0f;
    m_bodySlipGrowthRate = 0.0f;
    m_bodySlipHistoryValid = false;
}