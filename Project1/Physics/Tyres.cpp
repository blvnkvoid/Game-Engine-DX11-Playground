#include "Tyres.h"
#include "../Cars/TyreCompounds.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <Windows.h>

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
