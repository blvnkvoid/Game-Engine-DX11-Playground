#pragma warning(push)
#pragma warning(disable : 26451) // Arithmetic overflow (the one you just found)
#pragma warning(disable : 26495) // Uninitialized member variable
#pragma warning(disable : 26812) // Prefer 'enum class' over 'enum'
#pragma warning(disable : 4099)  // Type name first seen using 'class' now seen using 'struct'
#pragma warning(disable : 4244)  // Conversion from 'double' to 'btScalar', possible loss of data
#pragma warning(disable : 26439) // This kind of function may not throw. Declare it 'noexcept'
#include <bullet/btBulletDynamicsCommon.h>
#pragma warning(pop)
#include "Handling.h"
#include "../Input/Input.h"
#include <Windows.h>
#include <cstdio>

#define LERP(a, b, t) (a + t * (b - a))
#define clamp(val, low, high) ((val) < (low) ? (low) : ((val) > (high) ? (high) : (val)))

Handling::Handling()
{
}

bool Handling::CheckResetRequested()
{
    bool rIsDown = GetAsyncKeyState('P') & 0x8000;
    bool request = (rIsDown && !rWasPressed);
    rWasPressed = rIsDown;
    if (request)
    {
        smoothedSteering = 0.0f;
        m_steeringVelocity = 0.0f;

        for (int i = 0; i < 4; i++)
        {
            m_wheels[i].compression = 0.0f;
            m_wheels[i].suspensionForce = 0.0f;
            m_wheels[i].isGrounded = false;
        }
    }
    return request;
}

void Handling::SetVehicleDefinition(
    const VehicleDefinition &definition)
{
    m_vehicle = definition;
    m_torqueManager.SetVehicleDefinition(definition);

    for (int i = 0; i < 4; i++)
    {
        m_wheels[i].localOffset = m_vehicle.wheelOffsets[i];

        m_wheels[i].localOffset.setY(
            m_wheels[i].localOffset.y() + 0.40f);

        if (i < 2)
        {
            m_tyres[i].SetTyreDefinition(definition.frontTyres);
            m_wheels[i].wheelInertia = m_vehicle.frontTyres.frontWheelInertia;
        }
        else
        {
            m_tyres[i].SetTyreDefinition(definition.rearTyres);
            m_wheels[i].wheelInertia = m_vehicle.rearTyres.rearWheelInertia;
        }
    }
}

void Handling::ProcessSuspensionData(int wheelIdx, WheelRayHit hitData)
{
    float droopExtension = 0.1f;

    if (hitData.isGrounded &&
        hitData.hitDist <= (m_vehicle.suspensionRestLength + droopExtension))
    {
        float diff = m_vehicle.suspensionRestLength - hitData.hitDist;

        m_wheels[wheelIdx].worldPos = hitData.hitPointWorld;
        m_wheels[wheelIdx].localVelocity = hitData.wheelVelocity;
        m_wheels[wheelIdx].groundNormal = hitData.groundNormal;
        m_wheels[wheelIdx].isGrounded = true;
        

        g_DebugTelemetry.diff[wheelIdx] = diff;

        float rawCompression = diff / m_vehicle.suspensionRestLength;

        float maxExtension =
            droopExtension / m_vehicle.suspensionRestLength;

        m_wheels[wheelIdx].compression =
            clamp(rawCompression, -maxExtension, 1.0f);
    }
    else
    {
        m_wheels[wheelIdx].isGrounded = false;
        m_wheels[wheelIdx].compression = 0.0f;
        m_wheels[wheelIdx].groundNormal = btVector3(0, 1, 0);

        g_DebugTelemetry.diff[wheelIdx] = 0.0f;
    }
}

SuspensionResults Handling::CalculateSuspension(float deltaTime)
{
    SuspensionResults results = {};

    float baseSupport[4] = {};
    float arbSupport[4] = {};

    btTransform tr;
    m_carBody->getMotionState()->getWorldTransform(tr);
    btVector3 carUp = tr.getBasis().getColumn(1);

    // Progressive anti-roll bar response.
    constexpr float arbReferenceDisplacement = 0.10f;
    constexpr float arbNonlinearBlend = 0.50f;

    float frontDisplacement =
        (m_wheels[0].compression - m_wheels[1].compression) *
        m_vehicle.suspensionRestLength;

    float rearDisplacement =
        (m_wheels[2].compression - m_wheels[3].compression) *
        m_vehicle.suspensionRestLength;

    auto CalculateARBForce = [&](float displacement, float stiffness)
    {
        float linearForce =
            stiffness * displacement;

        float nonlinearForce =
            stiffness * displacement * abs(displacement) /
            arbReferenceDisplacement;

        return linearForce * (1.0f - arbNonlinearBlend) +
               nonlinearForce * arbNonlinearBlend;
    };

    float frontRollForce =
        CalculateARBForce(
            frontDisplacement,
            m_vehicle.frontARBStiffness);

    float rearRollForce =
        CalculateARBForce(
            rearDisplacement,
            m_vehicle.rearARBStiffness);

    for (int i = 0; i < 4; i++)
    {
        results.wheels[i].active = false;

        if (!m_wheels[i].isGrounded)
        {
            continue;
        }

        bool front = i < 2;

        btVector3 wheelWorldPos = tr * m_wheels[i].localOffset;
        btVector3 relPos = wheelWorldPos - tr.getOrigin();

        float springVel = ((m_wheels[i].compression - m_wheels[i].lastCompression) * m_vehicle.suspensionRestLength) / deltaTime;
        m_wheels[i].suspensionRelativeVelocity = springVel;

        float vel = m_wheels[i].suspensionRelativeVelocity;
        float absVel = abs(vel);
        float springRate = front ? m_vehicle.suspension.frontSpringRate : m_vehicle.suspension.rearSpringRate;
        //float springForce = m_wheels[i].compression * m_vehicle.suspensionRestLength * springRate;

        constexpr float springProgression = 0.25f;
        constexpr float referenceCompression = 0.50f;

        float compression = max(m_wheels[i].compression, 0.0f);
        float compressionTravel =
            compression * m_vehicle.suspensionRestLength;

        float springForce =
            compressionTravel * springRate *
            (1.0f + springProgression *
                        (compression - 2.0f * referenceCompression));


        float stiffnessRatio =
            1.0f + 2.0f * springProgression *
                       (compression - referenceCompression);

        float progressiveDampingScale =
            sqrtf(max(stiffnessRatio, 0.01f));

        // Continuous digressive damping.
        float slowDamping = 0.0f;
        float fastDamping = 0.0f;
        float threshold = 0.0f;

        if (vel > 0.0f)
        {
            slowDamping = front
                              ? m_vehicle.suspension.frontSlowBump
                              : m_vehicle.suspension.rearSlowBump;

            fastDamping = front
                              ? m_vehicle.suspension.frontFastBump
                              : m_vehicle.suspension.rearFastBump;

            threshold = front
                            ? m_vehicle.suspension.frontFastBumpThreshold
                            : m_vehicle.suspension.rearFastBumpThreshold;
        }
        else
        {
            slowDamping = front
                              ? m_vehicle.suspension.frontRebound
                              : m_vehicle.suspension.rearRebound;

            fastDamping = front
                              ? m_vehicle.suspension.frontFastRebound
                              : m_vehicle.suspension.rearFastRebound;

            threshold = front
                            ? m_vehicle.suspension.frontFastReboundThreshold
                            : m_vehicle.suspension.rearFastReboundThreshold;
        }

        threshold = max(threshold, 0.0f);

        float slowForce = min(absVel, threshold) * slowDamping;

        float fastForce = max(absVel - threshold, 0.0f) * fastDamping;

        float dampingForce =
            (vel >= 0.0f ? 1.0f : -1.0f) *
            (slowForce + fastForce) *
            m_vehicle.suspension.dampingScale;

        

        dampingForce *= progressiveDampingScale;

        dampingForce *= 0.50f;



        float bumpStopForce = 0.0f;

        float bumpStopStart = m_vehicle.suspension.bumpStopStart;

        if (compression > bumpStopStart)
        {
            float excessCompression = compression - bumpStopStart;

            float engagement =
                excessCompression / max(1.0f - bumpStopStart, 0.001f);

            float excessTravel =
                excessCompression * m_vehicle.suspensionRestLength;

            bumpStopForce =
                excessTravel *
                m_vehicle.suspension.bumpStopRate *
                engagement;
        }
        baseSupport[i] = max(
            springForce + dampingForce + bumpStopForce,
            0.0f);

        m_wheels[i].lastCompression = m_wheels[i].compression;
        g_DebugTelemetry.dampingForce[i] = dampingForce;
    }

        // Paired anti-roll bar load redistribution.
    auto DistributeARB = [&](int left, int right, float requestedForce)
    {
        if (!m_wheels[left].isGrounded ||
            !m_wheels[right].isGrounded)
        {
            return;
        }

        float transfer = clamp(
            requestedForce,
            -baseSupport[left],
            baseSupport[right]);

        arbSupport[left] = transfer;
        arbSupport[right] = -transfer;
    };

    DistributeARB(0, 1, frontRollForce);
    DistributeARB(2, 3, rearRollForce);

    // Final suspension force application.
    for (int i = 0; i < 4; i++)
    {
        results.wheels[i].active = false;

        if (!m_wheels[i].isGrounded)
        {
            m_wheels[i].suspensionForce = 0.0f;
            continue;
        }

        float totalForceScalar =
            baseSupport[i] + arbSupport[i];

        m_wheels[i].suspensionForce = totalForceScalar;

        if (totalForceScalar > 0.0f)
        {
            btVector3 wheelWorldPos =
                tr * m_wheels[i].localOffset;

            btVector3 relPos =
                wheelWorldPos - tr.getOrigin();

            
            btVector3 finalForce = carUp * totalForceScalar;

            results.wheels[i].force[0] = finalForce.x();
            results.wheels[i].force[1] = finalForce.y();
            results.wheels[i].force[2] = finalForce.z();

            results.wheels[i].offset[0] = relPos.x();
            results.wheels[i].offset[1] = relPos.y();
            results.wheels[i].offset[2] = relPos.z();

            results.wheels[i].active = true;
        }
    }
    return results;
}

PhysicsAdvice Handling::CalculateFriction(float steeringInput, const btTransform &tr, float currentSpeed, float carMass, float throttle, float brake, float deltaTime)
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
    float lowSpeedAngle = m_vehicle.lowSpeedSteerAngle;
    float highSpeedAngle = m_vehicle.highSpeedSteerAngle;
    float speedNormalization = clamp(speedKMH / 250.0f, 0.0f, 1.0f);
    float currentMaxSteer = lowSpeedAngle + (speedNormalization * (highSpeedAngle - lowSpeedAngle));

    constexpr float extraSteerAngle = 0.30f;
    constexpr float extraSteerFadeSpeed = 60.0f;

    float lowSpeedSteerFactor = 1.0f - clamp(abs(speedKMH) / extraSteerFadeSpeed, 0.0f, 1.0f);

    currentMaxSteer += extraSteerAngle * lowSpeedSteerFactor;

    /* float speedFactor = clamp(speedKMH / 180.0f, 0.0f, 1.0f);
    float steerInSpeed = 7.0f - speedFactor * 1.5f;
    float returnSpeed = 7.0f - speedFactor * 1.5f;
    float steeringSmoothSpeed = (abs(steeringInput) < 0.1f) ? returnSpeed : steerInSpeed;
    float steeringAlpha = clamp(steeringSmoothSpeed * deltaTime, 0.0f, 1.0f);

    smoothedSteering = LERP(smoothedSteering, steeringInput, steeringAlpha);
    float steeringValue = smoothedSteering * currentMaxSteer;*/

    // Steering 2.0 — GT3-inspired spring-damper dynamics

    constexpr float steeringSpring = 100.0f;
    constexpr float steeringDamping = 22.0f;
    constexpr float centringSpring = 80.0f;
    constexpr float maxAngularSpeed = 2.0943951f;

    float target = clamp(steeringInput, -1.0f, 1.0f);

    float maxSteeringVelocity =
        maxAngularSpeed / max(currentMaxSteer, 0.001f);

    float acceleration =
        (target - smoothedSteering) * steeringSpring -
        m_steeringVelocity * steeringDamping;

    // Additional acceleration towards the centre.
    bool isReturning =
        (smoothedSteering > 0.0f && target < smoothedSteering) ||
        (smoothedSteering < 0.0f && target > smoothedSteering);

    if (isReturning)
    {
        acceleration -= smoothedSteering * centringSpring;
    }

    // Integrate steering velocity.
    m_steeringVelocity += acceleration * deltaTime;

    m_steeringVelocity = clamp(
        m_steeringVelocity,
        -maxSteeringVelocity,
        maxSteeringVelocity);

    // Integrate steering position.
    float nextSteering =
        smoothedSteering + m_steeringVelocity * deltaTime;

    // Prevent overshooting the requested steering position.
    if ((smoothedSteering <= target && target <= nextSteering) ||
        (target <= smoothedSteering && nextSteering <= target))
    {
        smoothedSteering = target;
        m_steeringVelocity = 0.0f;
    }
    else
    {
        smoothedSteering = clamp(nextSteering, -1.0f, 1.0f);
    }

    currentMaxSteer *= 0.5f;

    float steeringValue = smoothedSteering * currentMaxSteer;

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

    float speed = worldVel.length();
    float rearWeightDistribution = 1.0f - m_vehicle.frontWeightDistribution;
    float staticFrontLoad = m_vehicle.mass * 9.81f * m_vehicle.frontWeightDistribution * 0.5f;
    float staticRearLoad = m_vehicle.mass * 9.81f * rearWeightDistribution * 0.5f;
    constexpr float airDensity = 1.225f;
    float dynamicPressure = 0.5f * airDensity * speed * speed;
    float frontDownforce = dynamicPressure * m_vehicle.frontDownforceCoeff;
    float rearDownforce = dynamicPressure * m_vehicle.rearDownforceCoeff;
    float frontAeroPerWheel = frontDownforce * 0.5f;
    float rearAeroPerWheel = rearDownforce * 0.5f;

    float loadResponseRate = m_vehicle.loadResponseRate;
    float loadAlpha = 1.0f - exp(-loadResponseRate * deltaTime);

    for (int i = 0; i < 4; i++)
    {
        advice.friction[i].active = false;

        if (!m_wheels[i].isGrounded)
        {
            m_wheels[i].lastCompression =
                -0.10f / m_vehicle.suspensionRestLength;

            m_wheels[i].suspensionForce = 0.0f;
            continue;
        }

        float springLoad = max(0.0f, m_wheels[i].suspensionForce);
        float baseLoad = (i < 2) ? staticFrontLoad : staticRearLoad;
        float aeroLoad = (i < 2) ? frontAeroPerWheel : rearAeroPerWheel;
        float dynamicDelta = springLoad - (baseLoad + aeroLoad);
        float rawLoad = baseLoad + aeroLoad + dynamicDelta * m_vehicle.loadTransferStrength;
        float effectiveLoad = clamp(rawLoad, 0.0f, 45000.0f);

        m_wheels[i].smoothedNormalLoad += (effectiveLoad - m_wheels[i].smoothedNormalLoad) * loadAlpha;
        float tyreLoad = m_wheels[i].smoothedNormalLoad;

        float steeringAngle = 0.0f;

        if (i < 2)
        {
            float ack = (steeringValue > 0) ? (i == 1 ? 1.12f : 0.92f) : (i == 0 ? 1.12f : 0.92f);
            steeringAngle = steeringValue * ack;
        }

        m_wheelSteeringAngles[i] = steeringAngle;

        float localSideVel = m_wheels[i].localVelocity.x();
        float localForwardVel = m_wheels[i].localVelocity.z();
        float currentVx = localForwardVel;
        float currentVy = localSideVel;

        // Ground-relative tyre contact basis.
        const btVector3 &groundNormal = m_wheels[i].groundNormal;

        btVector3 steeredForward =
            btMatrix3x3(btQuaternion(carUp, steeringAngle)) * carForward;

        // Project the wheel heading onto the road surface.
        btVector3 wheelForwardDir =
            steeredForward -
            groundNormal * steeredForward.dot(groundNormal);

        // Protect against degenerate projections.
        if (wheelForwardDir.length2() < 0.000001f)
        {
            wheelForwardDir = carRight.cross(groundNormal);
        }

        if (wheelForwardDir.length2() < 0.000001f)
        {
            wheelForwardDir = groundNormal.cross(btVector3(0, 0, 1));
        }

        wheelForwardDir.normalize();

        btVector3 wheelRightDir =
            groundNormal.cross(wheelForwardDir).normalized();

        // Store the contact basis.
        m_wheels[i].wheelForwardDir = wheelForwardDir;
        m_wheels[i].wheelRightDir = wheelRightDir;

        // Convert the existing chassis-local velocity back to world space.
        btVector3 wheelVelocityWorld =
            tr.getBasis() * m_wheels[i].localVelocity;

        // Measure velocity along the actual road-relative tyre axes.
        float tireSlipVel = wheelVelocityWorld.dot(wheelRightDir);
        float tireForwardVel = wheelVelocityWorld.dot(wheelForwardDir);

        m_wheels[i].roadForwardSpeed = tireForwardVel;

        float wheelRadius = (i < 2) ? m_vehicle.frontTyres.wheelRadius : m_vehicle.rearTyres.wheelRadius;
        float wheelLinearSpeed = m_wheels[i].angularVelocity * wheelRadius;
        float roadSpeed = tireForwardVel;
        float slipRatio = (wheelLinearSpeed - roadSpeed) / max(abs(roadSpeed), 1.0f);

        /*
        float slipAngle = 0.0f;

        if (abs(tireForwardVel) > 0.5f)
        {
            float slipDenom = max(abs(tireForwardVel), 8.0f);
            slipAngle = atan2(tireSlipVel, slipDenom);
        }*/

        float slipAngle = atan2(
            tireSlipVel,
            max(abs(tireForwardVel), 0.1f));

        float compressionTravel =
            m_wheels[i].compression * m_vehicle.suspensionRestLength;

        float camberDeg =
            (i < 2)
                ? m_vehicle.frontTyres.staticCamber
                : m_vehicle.rearTyres.staticCamber;

        float camberGain =
            (i < 2)
                ? m_vehicle.frontTyres.CamberGain
                : m_vehicle.rearTyres.CamberGain;

        // Existing suspension-induced camber.
        camberDeg += compressionTravel * camberGain;

        // Actual steered wheel axle before ground projection.
        const btVector3 steeredRight =
            btMatrix3x3(btQuaternion(carUp, steeringAngle)) * carRight;

        // Wheel inclination relative to the road.
        const float inclination = btAsin(
            clamp(steeredRight.dot(groundNormal), -1.0f, 1.0f));

        // Convert to signed camber for each side.
        // Convention: negative camber means top of tyre leaning inward.
        const float sideSign = (i % 2 == 0) ? -1.0f : 1.0f;

        constexpr float camberRadToDeg = 57.2957795f;

        camberDeg += inclination * sideSign * camberRadToDeg;

        float currentWheelTheta = 0.0f;
        float currentWheelMu = 0.0f;
        float telemetryVx = 0.0f;
        float telemetryVy = 0.0f;

        float frictionForceScalar = m_tyres[i].Update(tyreLoad, slipAngle, speedKMH, currentVx, currentVy, currentWheelTheta, currentWheelMu, telemetryVx, telemetryVy, camberDeg, i, slipRatio, deltaTime, tireForwardVel,
                                                      tireSlipVel);


        m_wheels[i].lateralForce = frictionForceScalar;

 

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
                i, currentSpeed, steeringInput, smoothedSteering, steeringAngle,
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

float Handling::CalculateLoadSensitiveMu(float normalLoad, float baseMu)
{
    float referenceLoad = 3500.0f; // typical static load per tyre
    float loadRatio = normalLoad / referenceLoad;
    loadRatio = clamp(loadRatio, 0.25f, 3.0f);
    float loadSensitivity = 0.12f;
    float mu = baseMu * (1.0f - loadSensitivity * (loadRatio - 1.0f));
    return clamp(mu, baseMu * 0.70f, baseMu * 1.15f);
}

void Handling::ApplyFrontLimitedSlipDifferential(float &frontLeftTorque, float &frontRightTorque, float deltaTime)
{
    float diffSpeed = m_wheels[0].angularVelocity - m_wheels[1].angularVelocity;
    float targetLockTorque = 0.0f;
    const float diffDeadzone = 3.0f;

    if (abs(diffSpeed) > diffDeadzone)
    {
        float effectiveDiffSpeed = diffSpeed - ((diffSpeed > 0.0f) ? diffDeadzone : -diffDeadzone);
        targetLockTorque = effectiveDiffSpeed * m_vehicle.lockStrength;
    }

    targetLockTorque = clamp(targetLockTorque, -m_vehicle.diffMaxLockTorque, m_vehicle.diffMaxLockTorque);

    float lockAlpha = 1.0f - exp(-18.0f * deltaTime);
    m_currentFrontLockTorque += (targetLockTorque - m_currentFrontLockTorque) * lockAlpha;

    float loadL = m_wheels[0].normalLoad;
    float loadR = m_wheels[1].normalLoad;
    float loadSum = max(loadL + loadR, 1.0f);
    float loadBias = (loadR - loadL) / loadSum;
    float targetLoadBiasTorque = loadBias * m_vehicle.diffLoadBiasStrength;

    targetLoadBiasTorque = clamp(targetLoadBiasTorque, -m_vehicle.diffMaxLoadBiasTorque, m_vehicle.diffMaxLoadBiasTorque);

    float totalDiffTorque = m_currentFrontLockTorque + targetLoadBiasTorque;


    totalDiffTorque = 0.0f;

    frontLeftTorque -= totalDiffTorque;
    frontRightTorque += totalDiffTorque;

    g_DebugTelemetry.diffSpeed = diffSpeed;
    g_DebugTelemetry.diffTargetTorque = targetLockTorque;
    g_DebugTelemetry.diffLockTorque[0] = m_currentFrontLockTorque;
    g_DebugTelemetry.diffLockTorque[1] = m_currentFrontLockTorque;
    g_DebugTelemetry.diffLoadBiasTorque = targetLoadBiasTorque;
    g_DebugTelemetry.diffTotalTorque = totalDiffTorque;
}

void Handling::ApplyRearLimitedSlipDifferential(float &rearLeftTorque, float &rearRightTorque, float deltaTime)
{
    float diffSpeed = m_wheels[2].angularVelocity - m_wheels[3].angularVelocity;
    float targetLockTorque = 0.0f;
    const float diffDeadzone = 3.0f;

    if (abs(diffSpeed) > diffDeadzone)
    {
        float effectiveDiffSpeed = diffSpeed - ((diffSpeed > 0.0f) ? diffDeadzone : -diffDeadzone);
        targetLockTorque = effectiveDiffSpeed * m_vehicle.lockStrength;
    }

    targetLockTorque = clamp(targetLockTorque, -m_vehicle.diffMaxLockTorque, m_vehicle.diffMaxLockTorque);

    float lockAlpha = 1.0f - exp(-18.0f * deltaTime);
    m_currentRearLockTorque += (targetLockTorque - m_currentRearLockTorque) * lockAlpha;

    float loadL = m_wheels[2].normalLoad;
    float loadR = m_wheels[3].normalLoad;
    float loadSum = max(loadL + loadR, 1.0f);
    float loadBias = (loadR - loadL) / loadSum;
    float targetLoadBiasTorque = loadBias * m_vehicle.diffLoadBiasStrength;

    targetLoadBiasTorque = clamp(targetLoadBiasTorque, -m_vehicle.diffMaxLoadBiasTorque, m_vehicle.diffMaxLoadBiasTorque);

    float totalDiffTorque = m_currentRearLockTorque + targetLoadBiasTorque;

    totalDiffTorque = 0.0f;

    rearLeftTorque -= totalDiffTorque;
    rearRightTorque += totalDiffTorque;

    g_DebugTelemetry.diffSpeed = diffSpeed;
    g_DebugTelemetry.diffTargetTorque = targetLockTorque;
    g_DebugTelemetry.diffLockTorque[2] = m_currentRearLockTorque;
    g_DebugTelemetry.diffLockTorque[3] = m_currentRearLockTorque;
    g_DebugTelemetry.diffLoadBiasTorque = targetLoadBiasTorque;
    g_DebugTelemetry.diffTotalTorque = totalDiffTorque;
}

PhysicsAdvice Handling::CalculateDrivingForces(float throttle, float brake, const btTransform &tr, float currentSpeed, float deltaTime)
{
    PhysicsAdvice advice;

    const bool handbrake = Input::GetCurrentInputs().handbrake;

    float frontDrivenAngularVel = (abs(m_wheels[0].angularVelocity) + abs(m_wheels[1].angularVelocity)) * 0.5f;
    float rearDrivenAngularVel = (abs(m_wheels[2].angularVelocity) + abs(m_wheels[3].angularVelocity)) * 0.5f;
    float drivenWheelAngularVel = frontDrivenAngularVel * m_vehicle.frontTorqueDistribution + rearDrivenAngularVel * m_vehicle.rearTorqueDistribution;

    TorqueOutput torque = m_torqueManager.Update(throttle, drivenWheelAngularVel, deltaTime);
    float totalDriveTorque = torque.wheelTorque[2] + torque.wheelTorque[3];

    float frontAxleTorque = totalDriveTorque * m_vehicle.frontTorqueDistribution;
    float rearAxleTorque = totalDriveTorque * m_vehicle.rearTorqueDistribution;

    float frontLeftTorque = frontAxleTorque * 0.5f;
    float frontRightTorque = frontAxleTorque * 0.5f;
    float rearLeftTorque = rearAxleTorque * 0.5f;
    float rearRightTorque = rearAxleTorque * 0.5f;

    if (m_vehicle.frontTorqueDistribution > 0.0f)
    {
        ApplyFrontLimitedSlipDifferential(frontLeftTorque, frontRightTorque, deltaTime);
    }

    if (m_vehicle.rearTorqueDistribution > 0.0f)
    {
        ApplyRearLimitedSlipDifferential(rearLeftTorque, rearRightTorque, deltaTime);
    }

    float wheelDriveTorque[4] = {frontLeftTorque, frontRightTorque, rearLeftTorque, rearRightTorque};

    int currentGear = m_torqueManager.GetCurrentGear();

    for (int i = 0; i < 4; i++)
    {
        float axleBrakeBias = (i < 2) ? m_vehicle.brakeBiasFront : m_vehicle.brakeBiasRear;
        float wheelDir = (m_wheels[i].angularVelocity >= 0.0f) ? 1.0f : -1.0f;
        float wheelRadius = (i < 2) ? m_vehicle.frontTyres.wheelRadius : m_vehicle.rearTyres.wheelRadius;

        m_wheels[i].driveTorque = wheelDriveTorque[i];

        float brakeTorque = brake * m_vehicle.brakeTorqueStrength * axleBrakeBias * wheelRadius;

        if (handbrake && i >= 2)
        {
            brakeTorque += 3000.0f;
        }

        m_wheels[i].brakeTorque = brakeTorque * wheelDir;

    m_wheels[i].tireReactionTorque =
            m_wheels[i].isGrounded
                ? m_tyres[i].GetLongitudinalForce() * wheelRadius
                : 0.0f;

        float driveTorque = m_wheels[i].driveTorque;
        float tireReactionTorque = m_wheels[i].tireReactionTorque;

        float netTorque =
            driveTorque -
            m_wheels[i].brakeTorque -
            tireReactionTorque;

        m_wheels[i].angularAcceleration = netTorque / m_wheels[i].wheelInertia;
        m_wheels[i].angularVelocity += m_wheels[i].angularAcceleration * deltaTime;

        if (m_wheels[i].brakeTorque != 0.0f)
        {
            if (m_wheels[i].angularVelocity * wheelDir < 0.0f)
            {
                m_wheels[i].angularVelocity = 0.0f;
            }
        }

        if (m_wheels[i].isGrounded)
        {
            float wheelForwardSpeed = m_wheels[i].roadForwardSpeed;
            float roadAngularVel = wheelForwardSpeed / wheelRadius;

            const float couplingRate = 0.0f;
            const float couplingAlpha = 1.0f - exp(-couplingRate * deltaTime);

            m_wheels[i].angularVelocity += (roadAngularVel - m_wheels[i].angularVelocity) * couplingAlpha;
        }

        m_wheels[i].angularVelocity = clamp(m_wheels[i].angularVelocity, -500.0f, 500.0f);

        float roadAngularVelocity =
            m_wheels[i].isGrounded
                ? m_wheels[i].roadForwardSpeed / wheelRadius
                : 0.0f;

        g_DebugTelemetry.wheelAngularVelocity[i] = m_wheels[i].angularVelocity;
        g_DebugTelemetry.roadAngularVelocity[i] = roadAngularVelocity;
        g_DebugTelemetry.wheelNetTorque[i] = netTorque;
        g_DebugTelemetry.driveTorque[i] = driveTorque;
        g_DebugTelemetry.brakeTorque[i] = brakeTorque;
        g_DebugTelemetry.tireReactionTorque[i] = tireReactionTorque;
        g_DebugTelemetry.wheelAngularAcceleration[i] = m_wheels[i].angularAcceleration;
    }
    btVector3 carForward = tr.getBasis().getColumn(2);

    btVector3 carUp = tr.getBasis().getColumn(1);
    for (int i = 0; i < 4; i++)
    {
        advice.friction[i].active = false;

        if (!m_wheels[i].isGrounded)
        {
            continue;
        }

        float wheelRadius = (i < 2) ? m_vehicle.frontTyres.wheelRadius : m_vehicle.rearTyres.wheelRadius;

        float slipResponseRate = m_vehicle.slipResponseRate;
        float slipAlpha = 1.0f - exp(-slipResponseRate * deltaTime);
        m_wheels[i].filteredSlipRatio += (m_wheels[i].slipRatio - m_wheels[i].filteredSlipRatio) * slipAlpha;

        float drivingForce = m_tyres[i].GetLongitudinalForce();
        float totalForce = drivingForce;

        m_wheels[i].tireReactionTorque = drivingForce * wheelRadius;
        m_wheels[i].longitudinalForce = totalForce;

        const btVector3 &wheelForwardDir = m_wheels[i].wheelForwardDir;

        advice.friction[i].force = wheelForwardDir * totalForce;
        advice.friction[i].offset =
            m_wheels[i].contactPointWorld -
            m_carBody->getCenterOfMassPosition();
        advice.friction[i].active = true;

        g_DebugTelemetry.drivingForce[i] = drivingForce;
        g_DebugTelemetry.longitudinalForce[i] = totalForce;
        g_DebugTelemetry.wheelTorque[i] = m_wheels[i].driveTorque;
        g_DebugTelemetry.throttle = throttle;
        g_DebugTelemetry.brake = brake;
    }

    return advice;
}

void Handling::ApplyYawDamping()
{
    btTransform tr;
    m_carBody->getMotionState()->getWorldTransform(tr);
    btVector3 carUp = tr.getBasis().getColumn(1);
    btVector3 angVel = m_carBody->getAngularVelocity();
    float yawRate = angVel.dot(carUp);
    float dampingTorque = -yawRate * m_vehicle.yawDamping;
    m_carBody->applyTorque(carUp * dampingTorque);
}

PhysicsAdvice Handling::CombinedForces(float steeringInput, const btTransform &tr, float currentSpeed, float carMass, float throttle, float brake, float deltaTime)
{
    //ApplyYawDamping();

    PhysicsAdvice lateralAdvice = CalculateFriction(steeringInput, tr, currentSpeed, carMass, throttle, brake, deltaTime);
    PhysicsAdvice driveAdvice = CalculateDrivingForces(throttle, brake, tr, currentSpeed, deltaTime);
    PhysicsAdvice combinedAdvice = {};

    for (int i = 0; i < 4; i++)
    {
        combinedAdvice.friction[i].active = false;
        combinedAdvice.friction[i].force = btVector3(0, 0, 0);
        combinedAdvice.friction[i].offset = btVector3(0, 0, 0);

        if (!lateralAdvice.friction[i].active && !driveAdvice.friction[i].active)
        {
            continue;
        }

        btVector3 lateralForce = lateralAdvice.friction[i].force;
        btVector3 longForce = driveAdvice.friction[i].force;
        btVector3 combinedForce = lateralForce + longForce;

        

        float effectiveLoad = m_wheels[i].normalLoad;
        float mu = g_DebugTelemetry.surfaceMu[i];
        float maxGrip = effectiveLoad * mu;

        float latMag = lateralForce.length();
        float longMag = longForce.length();
        float total = sqrt(latMag * latMag + longMag * longMag);

        combinedAdvice.friction[i].force = combinedForce;
        combinedAdvice.friction[i].offset =
            lateralAdvice.friction[i].active
                ? lateralAdvice.friction[i].offset
                : driveAdvice.friction[i].offset;
        combinedAdvice.friction[i].active = true;

        if (currentSpeed > 100.0f)
        {
            static unsigned long long combinedDebugCounter[4] = {};
            if (++combinedDebugCounter[i] % 12ULL == 0ULL)
            {
                const btVector3 localLat = tr.getBasis().transpose() * lateralForce;
                const btVector3 localLong = tr.getBasis().transpose() * longForce;
                const btVector3 localCombined = tr.getBasis().transpose() * combinedForce;
                char dbg[480];
                snprintf(dbg, sizeof(dbg),
                    "[PZ][COMBINED][W%d] latLocal=(%.3f,%.3f,%.3f) "
                    "longLocal=(%.3f,%.3f,%.3f) totalLocal=(%.3f,%.3f,%.3f) "
                    "gripLimit=%.2f\n", i,
                    localLat.x(),localLat.y(),localLat.z(),
                    localLong.x(),localLong.y(),localLong.z(),
                    localCombined.x(),localCombined.y(),localCombined.z(),maxGrip);
                OutputDebugStringA(dbg);
            }
        }

        float gripDenominator = max(maxGrip, 0.001f);
        float wheelRadius = (i < 2) ? m_vehicle.frontTyres.wheelRadius : m_vehicle.rearTyres.wheelRadius;

        g_DebugTelemetry.combinedMaxGrip[i] = maxGrip;
        g_DebugTelemetry.combinedTotalForce[i] = total;

        g_DebugTelemetry.finalLongitudinalForce[i] = longForce.dot(tr.getBasis().getColumn(2));
        g_DebugTelemetry.finalLateralForce[i] = lateralForce.length();

        g_DebugTelemetry.longitudinalGripUtilization[i] = longMag / gripDenominator;
        g_DebugTelemetry.lateralGripUtilization[i] = latMag / gripDenominator;
        g_DebugTelemetry.combinedGripUtilization[i] = total / gripDenominator;
        g_DebugTelemetry.reactionTorqueForceMismatch[i] = (m_wheels[i].tireReactionTorque / wheelRadius) - g_DebugTelemetry.finalLongitudinalForce[i];
    }

    return combinedAdvice;
}

void Handling::Cleanup()
{
}