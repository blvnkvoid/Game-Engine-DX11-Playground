#pragma warning(push)
#pragma warning(disable : 26451)
#pragma warning(disable : 26495)
#pragma warning(disable : 26812)
#pragma warning(disable : 4099)
#pragma warning(disable : 4244)
#pragma warning(disable : 26439)
#include <bullet/btBulletDynamicsCommon.h>
#pragma warning(pop)

#include "PhysicsEngine.h"
#include "../Input/Input.h"
#include "../SharedVehicleTypes.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <Windows.h>
#include "PlanarCollision.h"
//#include "BulletDebugDrawer.h"

PhysicsEngine::PhysicsEngine()
{
    m_passedStartMeta = false;
    m_passedSector1 = false;
    m_passedSector2 = false;
}

void PhysicsEngine::Initialize()
{
    m_collisionConfig = new btDefaultCollisionConfiguration();
    m_dispatcher = new btCollisionDispatcher(m_collisionConfig);
    gContactAddedCallback = PhysicsEngine::CustomInternalEdgeCallback;
    m_broadphase = new btDbvtBroadphase();
    m_solver = new btSequentialImpulseConstraintSolver();
    //m_dynamicsWorld = new btDiscreteDynamicsWorld(m_dispatcher, m_broadphase, m_solver, m_collisionConfig);

    m_dynamicsWorld = new PlanarCollisionWorld(
        m_dispatcher,
        m_broadphase,
        m_solver,
        m_collisionConfig);

    m_dynamicsWorld->setDebugDrawer(&m_debugDrawer);

    m_dynamicsWorld->setGravity(btVector3(0, -9.81f, 0));
    m_dynamicsWorld->getSolverInfo().m_globalCfm = 0.00000f;
    m_dynamicsWorld->getSolverInfo().m_erp2 = 0.02f;
}

void PhysicsEngine::SetConfiguredVehicleDefinition(
    const VehicleDefinition &definition)
{
    m_configuredVehicle = definition;

    m_torqueManager.SetVehicleDefinition(definition);
    m_torqueManager.SetWheels(m_wheel->GetWheels());

    m_tyres->SetVehicleDefinition(definition);

    m_wheel->SetVehicleDefinition(definition);

    m_tyres->ResetBodySlipHistory();
}

bool PhysicsEngine::GetGroundHeight(
    float x,
    float z,
    float &groundHeight) const
{
    if (!m_dynamicsWorld)
        return false;

    // Cast vertically through the track.
    const btVector3 rayFrom(x, 10000.0f, z);
    const btVector3 rayTo(x, -10000.0f, z);

    btCollisionWorld::ClosestRayResultCallback rayCallback(
        rayFrom,
        rayTo);

    m_dynamicsWorld->rayTest(
        rayFrom,
        rayTo,
        rayCallback);

    if (!rayCallback.hasHit())
        return false;

    groundHeight = rayCallback.m_hitPointWorld.y();

    return true;
}

btVector3 PhysicsEngine::ProjectToGround(const btVector3 &approximatePosition, float clearance) const
{
    btVector3 rayStart = approximatePosition + btVector3(0.0f, 20.0f, 0.0f);
    btVector3 rayEnd = approximatePosition - btVector3(0.0f, 50.0f, 0.0f);
    btCollisionWorld::ClosestRayResultCallback hit(rayStart, rayEnd);

    m_dynamicsWorld->rayTest(rayStart, rayEnd, hit);

    if (hit.hasHit())
    {
        return hit.m_hitPointWorld + hit.m_hitNormalWorld * clearance;
    }

    return approximatePosition;
}

void PhysicsEngine::SetVehicleDefinition(const VehicleDefinition &definition)
{
    m_vehicle = definition;
}

void PhysicsEngine::SetStartTransform(const btTransform &transform)
{
    m_startTransform = transform;

    constexpr float referenceRideHeight = 0.70f;

    float heightOffset =
        m_vehicle.suspensionRestLength - referenceRideHeight;

    m_startTransform.getOrigin().setY(
        m_startTransform.getOrigin().y() + heightOffset);
}

void PhysicsEngine::SetTrackTiming(const TrackTimingEntry &timing)
{
    m_timing = timing;
}

void PhysicsEngine::SetSuspension(Suspension *suspension)
{
    m_suspension = suspension;
}

void PhysicsEngine::TeleportCar(float x, float y, float z)
{
    btTransform t;
    t.setIdentity();
    t.setOrigin(btVector3(x, y, z));

    m_carBody->setWorldTransform(t);

    if (m_carBody->getMotionState())
    {
        m_carBody->getMotionState()->setWorldTransform(t);
    }

    m_carBody->setLinearVelocity(btVector3(0, 0, 0));
    m_carBody->setAngularVelocity(btVector3(0, 0, 0));
    m_carBody->activate(true);
}

void PhysicsEngine::CreatePhysicsWorld()
{
    m_groundBody = nullptr;

    const float bodyWidthPadding = 0.10f;
    const float bodyLengthPadding = 0.10f;
    const float bodyHeightPadding = 0.10f;

    const float halfWidth = m_vehicle.Offset_X + bodyWidthPadding;
    const float halfLength = m_vehicle.bodyLength * 0.5f + bodyLengthPadding;
    const float halfHeight = m_vehicle.bodyHeight * 0.5f + bodyHeightPadding;
    const float collisionHeight = m_vehicle.bodyHeight * 0.5f - bodyHeightPadding;

    btBoxShape *box = new btBoxShape(btVector3(halfWidth, halfHeight, halfLength));
    m_collisionShapes.push_back(box);

    btCompoundShape *compound = new btCompoundShape();
    m_collisionShapes.push_back(compound);

    btTransform localTrans;
    localTrans.setIdentity();

    localTrans.setOrigin(btVector3(0.0f, collisionHeight, 0.0f));

    compound->addChildShape(localTrans, box);

    btVector3 localInertia(0, 0, 0);
    compound->calculateLocalInertia(m_vehicle.mass, localInertia);
    localInertia.setY(localInertia.y() * m_vehicle.yawInertiaScale);
    localInertia.setX(localInertia.x() * m_vehicle.pitchInertiaScale);
    localInertia.setZ(localInertia.z() * m_vehicle.rollInertiaScale);

    btTransform carTransform = m_startTransform;
    btDefaultMotionState *carMotionState = new btDefaultMotionState(carTransform);
    m_motionStates.push_back(carMotionState);

    btRigidBody::btRigidBodyConstructionInfo carRBInfo(m_vehicle.mass, carMotionState, compound, localInertia);
    m_carBody = new btRigidBody(carRBInfo);
    static_cast<PlanarCollisionWorld *>(m_dynamicsWorld)
        ->SetPlanarVehicle(m_carBody);

    m_tyres->SetPhysicsPointers(m_carBody);
    m_suspension->SetPhysicsPointers(m_carBody);

    m_carBody->setMassProps(m_vehicle.mass, localInertia);
    m_carBody->updateInertiaTensor();
    m_carBody->setActivationState(ACTIVE_TAG);
    m_carBody->setDeactivationTime(1.0f);
    m_carBody->setSleepingThresholds(0.1f, 0.1f);
    m_carBody->setRestitution(0.0f);
    m_carBody->setFriction(0.02f);

    m_dynamicsWorld->addRigidBody(m_carBody, btBroadphaseProxy::DefaultFilter, btBroadphaseProxy::AllFilter);

    //m_carBody->setCcdMotionThreshold(1.0f / 300.0f);
    //m_carBody->setCcdSweptSphereRadius(0.2f);
}

DirectX::XMMATRIX PhysicsEngine::btTransformToXMMATRIX(const btTransform &worldTransform)
{
    btScalar m[16];
    worldTransform.getOpenGLMatrix(m);
    DirectX::XMMATRIX mat = DirectX::XMMATRIX(
        (float)m[0], (float)m[1], (float)m[2], (float)m[3],
        (float)m[4], (float)m[5], (float)m[6], (float)m[7],
        (float)m[8], (float)m[9], (float)m[10], (float)m[11],
        (float)m[12], (float)m[13], (float)m[14], (float)m[15]);
    return mat;
}

void PhysicsEngine::GetCarTransform(btTransform &outTrans)
{
    if (m_carBody)
    {
        m_carBody->getMotionState()->getWorldTransform(outTrans);
    }
    else
    {
        outTrans.setIdentity();
    }
}

void PhysicsEngine::AddTriangleMeshCollider(
    const std::vector<SharedVertex> &vertices,
    const std::vector<UINT> &indices)
{
    if (vertices.empty() || indices.empty())
        return;

    OutputDebugStringA("[BULLET] Starting collision mesh\n");

    if (indices.size() % 3 != 0)
    {
        OutputDebugStringA("[BULLET] Invalid triangle count!\n");
        return;
    }

    for (size_t i = 0; i < indices.size(); ++i)
    {
        if (indices[i] >= vertices.size())
        {
            OutputDebugStringA("[BULLET] Invalid collision index!\n");
            return;
        }
    }

    OutputDebugStringA("[BULLET] Indices validated\n");

    btIndexedMesh part{};

    auto storage = std::make_unique<CollisionMeshStorage>();

    storage->vertices = vertices;
    storage->indices = indices;

    part.m_numTriangles =
        static_cast<int>(indices.size() / 3);

    part.m_triangleIndexBase =
        reinterpret_cast<const unsigned char *>(
            storage->indices.data());

    part.m_triangleIndexStride = 3 * sizeof(UINT);

    part.m_numVertices =
        static_cast<int>(vertices.size());

    part.m_vertexBase =
        reinterpret_cast<const unsigned char *>(
            &storage->vertices[0].pos);

    part.m_vertexStride = sizeof(SharedVertex);

    part.m_indexType = PHY_INTEGER;
    part.m_vertexType = PHY_FLOAT;

    OutputDebugStringA("[BULLET] Indexed mesh configured\n");

    auto *meshInterface = new btTriangleIndexVertexArray();
    meshInterface->addIndexedMesh(part, PHY_INTEGER);

    OutputDebugStringA("[BULLET] Mesh interface created\n");

    // Build Bullet's BVH collision shape.
    auto *trimeshShape =
        new btBvhTriangleMeshShape(meshInterface, false);

    OutputDebugStringA("[BULLET] BVH constructed successfully!\n");

    trimeshShape->setMargin(0.0f);
    m_collisionShapes.push_back(trimeshShape);

    // TEMPORARILY DISABLED FOR DIAGNOSTICS:
    //
    // auto* infoMap = new btTriangleInfoMap();
    // btGenerateInternalEdgeInfo(trimeshShape, infoMap);
    // trimeshShape->setTriangleInfoMap(infoMap);

    OutputDebugStringA("[BULLET] Internal-edge generation skipped\n");

    btTransform trans;
    trans.setIdentity();

    auto *motionState = new btDefaultMotionState(trans);
    m_motionStates.push_back(motionState);

    btRigidBody::btRigidBodyConstructionInfo rbInfo(
        0.0f,
        motionState,
        trimeshShape,
        btVector3(0, 0, 0));

    auto *body = new btRigidBody(rbInfo);

    body->setCollisionFlags(
        body->getCollisionFlags() |
        btCollisionObject::CF_CUSTOM_MATERIAL_CALLBACK);

    body->setFriction(0.05f);
    body->setRestitution(0.0f);

    m_dynamicsWorld->addRigidBody(
        body,
        btBroadphaseProxy::StaticFilter,
        btBroadphaseProxy::AllFilter);

    m_trackBodies.push_back(body);
    m_meshInterfaces.push_back(meshInterface);
    m_collisionMeshStorage.push_back(std::move(storage));

    OutputDebugStringA("[BULLET] COLLIDER READY!\n");
}

void PhysicsEngine::ResetCar()
{
    if (!m_carBody)
        return;

    m_carBody->setLinearVelocity(btVector3(0, 0, 0));
    m_carBody->setAngularVelocity(btVector3(0, 0, 0));
    m_carBody->clearForces();

    btTransform resetTr = m_startTransform;
    m_carBody->setWorldTransform(resetTr);

    if (m_carBody->getMotionState())
    {
        m_carBody->getMotionState()->setWorldTransform(resetTr);
    }

    m_carBody->activate(true);
    m_carBody->setActivationState(DISABLE_DEACTIVATION);
    m_carBody->applyCentralImpulse(btVector3(0, -0.01f, 0));
    m_carBody->setActivationState(ACTIVE_TAG);
}

auto HorizontalDistance = [](const btVector3 &a, const btVector3 &b)
{
    const float dx = a.x() - b.x();
    const float dz = a.z() - b.z();
    return std::sqrt(dx * dx + dz * dz);
};

PhysicsAdvice PhysicsEngine::CalculateDrivingForces(
    float throttle,
    float brake,
    const btTransform &tr,
    float currentSpeed,
    float deltaTime,
    const VehicleDefinition &definition)
{
    WheelInfo *wheels = m_wheel->GetWheels();

    const bool handbrake =
        Input::GetCurrentInputs().handbrake;

    TorqueOutput torque =
        m_torqueManager.CalculateDriveTorque(throttle, deltaTime);

    int currentGear = m_torqueManager.GetCurrentGear();

    for (int i = 0; i < 4; i++)
    {
        float wheelDir =
            (wheels[i].angularVelocity >= 0.0f)
                ? 1.0f
                : -1.0f;

        float wheelRadius = (i < 2)
                                ? m_configuredVehicle.frontTyres.wheelRadius
                                : m_configuredVehicle.rearTyres.wheelRadius;
        wheels[i].driveTorque = torque.wheelTorque[i];

        wheels[i].brakeTorque =
            m_brakes->CalculateBrakeTorque(
                i, brake, handbrake, wheelRadius,
                wheels[i].angularVelocity);

        float brakeTorque =
            wheels[i].brakeTorque * wheelDir;

        m_wheel->UpdateWheel(
            i, wheelRadius,
            m_tyres->GetLongitudinalForce(i),
            deltaTime);

        g_DebugTelemetry.brakeTorque[i] = brakeTorque;
    }

    return m_tyres->CalculateLongitudinalForces(
        throttle, brake, tr, deltaTime);
}


PhysicsAdvice PhysicsEngine::CombinedForces(float steeringInput, const btTransform &tr, float currentSpeed, float carMass, float throttle, float brake, float deltaTime)
{
    WheelInfo *wheels = m_wheel->GetWheels();
    PhysicsAdvice lateralAdvice = m_tyres->CalculateFriction(steeringInput, tr, currentSpeed, carMass, throttle, brake, deltaTime);
    PhysicsAdvice driveAdvice = CalculateDrivingForces(throttle, brake, tr, currentSpeed, deltaTime, m_vehicle);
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

        float effectiveLoad = wheels[i].normalLoad;
        float mu = g_DebugTelemetry.surfaceMu[i];
        float maxGrip = effectiveLoad * mu;

        float latMag = lateralForce.length();
        float longMag = longForce.length();
        float total = sqrt(latMag * latMag + longMag * longMag);

        combinedAdvice.friction[i].force = combinedForce;
        combinedAdvice.friction[i].offset = lateralAdvice.friction[i].active ? lateralAdvice.friction[i].offset : driveAdvice.friction[i].offset;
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
                         "gripLimit=%.2f\n",
                         i,
                         localLat.x(), localLat.y(), localLat.z(),
                         localLong.x(), localLong.y(), localLong.z(),
                         localCombined.x(), localCombined.y(), localCombined.z(), maxGrip);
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
        g_DebugTelemetry.reactionTorqueForceMismatch[i] = (wheels[i].tireReactionTorque / wheelRadius) - g_DebugTelemetry.finalLongitudinalForce[i];
    }

    return combinedAdvice;
}


void PhysicsEngine::Update(float deltaTime, SharedVehicleInputs inputs)
{
    using Clock = std::chrono::steady_clock;

    static auto previousCall = Clock::now();
    static auto previousReport = Clock::now();
    static int updateCount = 0;

    const auto now = Clock::now();
    const float measuredDelta = std::chrono::duration<float>(now - previousCall).count();
    previousCall = now;
    ++updateCount;

    const float reportSeconds = std::chrono::duration<float>(now - previousReport).count();

    if (reportSeconds >= 1.0f)
    {
        char buffer[256];
        snprintf(buffer, sizeof(buffer), "Physics Update calls: %.1f Hz | Passed dt: %.3f ms | Measured dt: %.3f ms\n", updateCount / reportSeconds, deltaTime * 1000.0f, measuredDelta * 1000.0f);
        OutputDebugStringA(buffer);
        updateCount = 0;
        previousReport = now;
    }

    static bool previousF9 = false;
    bool currentF9 = (GetAsyncKeyState(VK_F9) & 0x8000) != 0;

    if (currentF9 && !previousF9)
        m_telemetryRecorder.Toggle("telemetry.csv");

    previousF9 = currentF9;

    constexpr double fixedDt = 1.0 / 240.0;
    constexpr double maxFrameDt = 0.25;

    if (deltaTime <= 0.0f)
        return;

    m_physicsAccumulator += std::min(static_cast<double>(deltaTime), maxFrameDt);

    while (m_physicsAccumulator >= fixedDt)
    {
        StepPhysics(static_cast<float>(fixedDt), inputs);
        m_physicsAccumulator -= fixedDt;
    }
}

bool PhysicsEngine::CheckResetRequested()
{
    bool rIsDown = GetAsyncKeyState('P') & 0x8000;
    bool request = (rIsDown && !rWasPressed);
    rWasPressed = rIsDown;

    if (request)
    {
        WheelInfo *wheels = m_wheel->GetWheels();

        for (int i = 0; i < 4; i++)
        {
            wheels[i].compression = 0.0f;
            wheels[i].suspensionForce = 0.0f;
            wheels[i].isGrounded = false;
        }
    }

    m_tyres->ResetBodySlipHistory();

    return request;
}

void PhysicsEngine::StepPhysics(float fixedDt, SharedVehicleInputs inputs)
{
    if ( CheckResetRequested())
        m_needsReset = true;

    if (m_needsReset)
    {
        this->ResetCar();
        m_needsReset = false;
        return;
    }

    btTransform tr;
    m_carBody->getMotionState()->getWorldTransform(tr);
    btVector3 carPos = tr.getOrigin();
    static float triggerCooldown = 0.0f;

    if (triggerCooldown > 0.0f)
        triggerCooldown -= fixedDt;

    if (triggerCooldown <= 0.0f)
    {
        if (HorizontalDistance(carPos, m_timing.startFinish) < m_timing.radius)
        {
            m_passedStartMeta = true;
            triggerCooldown = 5.0f;
        }
        else if (HorizontalDistance(carPos, m_timing.sector1) < m_timing.radius)
        {
            m_passedSector1 = true;
            triggerCooldown = 5.0f;
        }
        else if (HorizontalDistance(carPos, m_timing.sector2) < m_timing.radius)
        {
            m_passedSector2 = true;
            triggerCooldown = 5.0f;
        }
    }

    btVector3 currentVel = m_carBody->getLinearVelocity();
    float speedKmh = currentVel.length() * 3.6f;
    g_DebugTelemetry.speed = speedKmh;
    g_DebugTelemetry.carY = tr.getOrigin().y();

    m_carBody->activate(true);
    btVector3 carUp = tr.getBasis().getColumn(1);

    for (int i = 0; i < 4; i++)
    {
        btVector3 localOff = m_wheel->GetWheelLocalOffset(i);
        float raycastOffsetUp = 1.0f;
        float restLength = m_vehicle.suspensionRestLength;
        float droopExtension = 0.1f;

        btVector3 rayStart = tr * (localOff + btVector3(0.0f, raycastOffsetUp, 0.0f));
        btVector3 rayDir = carUp * -1.0f;
        btVector3 rayEnd = rayStart + rayDir * (restLength + raycastOffsetUp + droopExtension);

        //btCollisionWorld::ClosestRayResultCallback rayCallback(rayStart, rayEnd);
        //m_dynamicsWorld->rayTest(rayStart, rayEnd, rayCallback);

        GroundRayCallback rayCallback(rayStart, rayEnd);
        m_dynamicsWorld->rayTest(rayStart, rayEnd, rayCallback);

        float hitType = 0.0f;

        if (rayCallback.hasHit())
        {
            const btCollisionObject *hitObject = rayCallback.m_collisionObject;

            if (hitObject == m_carBody)
            {
                hitType = 2.0f;
            }
            else
            {
                bool isTrack = false;

                for (const btRigidBody *trackBody : m_trackBodies)
                {
                    if (hitObject == trackBody)
                    {
                        isTrack = true;
                        break;
                    }
                }

                hitType = isTrack ? 1.0f : 3.0f;
            }
        }

        g_DebugTelemetry.raycastHitType[i] = hitType;

        WheelRayHit hit;
        hit.isGrounded = rayCallback.hasHit();

        if (hit.isGrounded)
        {
            btVector3 normal = rayCallback.m_hitNormalWorld;

            if (normal.y() < 0.70f)
            {
                hit.isGrounded = false;
                hit.hitDist = restLength + droopExtension;
                hit.wheelVelocity = btVector3(0, 0, 0);
                hit.hitPointWorld = btVector3(0, 0, 0);
            }

            if (normal.y() > 0.95f)
            {
                normal = btVector3(0, 1, 0);
            }

            g_DebugTelemetry.yNormal = normal.y();
            g_DebugTelemetry.groundY = rayCallback.m_hitPointWorld.y();

            btVector3 wheelPointWorldOffset = tr.getBasis() * localOff;
            btVector3 velocityWorld = m_carBody->getVelocityInLocalPoint(wheelPointWorldOffset);

            hit.wheelVelocity.setX(velocityWorld.dot(tr.getBasis().getColumn(0)));
            hit.wheelVelocity.setY(velocityWorld.dot(tr.getBasis().getColumn(1)));
            hit.wheelVelocity.setZ(velocityWorld.dot(tr.getBasis().getColumn(2)));

            float rawHitDist = (rayCallback.m_hitPointWorld - rayStart).length() - raycastOffsetUp;
            hit.hitDist = rawHitDist;
            hit.hitPointWorld = rayCallback.m_hitPointWorld;

            btVector3 wheelWorldPos = tr * localOff;
            float heightDifference = wheelWorldPos.y() - rayCallback.m_hitPointWorld.y();
            g_DebugTelemetry.tyreForceHeightError[i] = hit.isGrounded ? heightDifference : 0.0f;
        }
        else
        {
            hit.hitDist = restLength + droopExtension;
            hit.wheelVelocity = btVector3(0, 0, 0);
            hit.hitPointWorld = btVector3(0, 0, 0);
            g_DebugTelemetry.tyreForceHeightError[i] = 0.0f;
        }

        // Update the virtual planar wheel collision guard.
        // The sphere follows the suspension's estimated
        // wheel center, not just the static wheel offset.

        const float wheelRadius =
            (i < 2)
                ? m_vehicle.frontTyres.wheelRadius
                : m_vehicle.rearTyres.wheelRadius;

        const float suspensionDistance =
            hit.isGrounded
                ? btMax(0.0f, hit.hitDist)
                : restLength + droopExtension;

        const btVector3 wheelCenter =
            rayStart +
            rayDir * (raycastOffsetUp +
                      suspensionDistance -
                      wheelRadius);

        const btScalar groundHeight =
            wheelCenter.y() - wheelRadius;

        static_cast<PlanarCollisionWorld *>(
            m_dynamicsWorld)
            ->SetWheelGuard(
                i,
                wheelCenter,
                wheelRadius, groundHeight);

        m_suspension->ProcessSuspensionData(i, hit);
    }

    btVector3 carCenter = tr.getOrigin();
    const float MAX_PHYSICS_FORCE = 40000.0f;
    SuspensionResults suspension = m_suspension->CalculateSuspension(fixedDt);

    for (int i = 0; i < 4; i++)
    {
        if (suspension.wheels[i].active)
        {
            btVector3 f(suspension.wheels[i].force[0], suspension.wheels[i].force[1], suspension.wheels[i].force[2]);
            btVector3 p(suspension.wheels[i].offset[0], suspension.wheels[i].offset[1], suspension.wheels[i].offset[2]);

            if (f.length() > MAX_PHYSICS_FORCE)
                f = f.normalized() * MAX_PHYSICS_FORCE;
            m_carBody->applyForce(f, p);
        }
    }

    PhysicsAdvice combinedAdvice = CombinedForces(inputs.steering, tr, speedKmh, m_carBody->getMass(), inputs.throttle, inputs.brake, fixedDt);

    static unsigned long long physicsDebugTick = 0;
    ++physicsDebugTick;
    const bool physicsDebug = true;
    const btVector3 debugAngularBefore = m_carBody->getAngularVelocity();
    btVector3 debugTyreTorqueSum(0, 0, 0);
    btVector3 debugTyreForceSum(0, 0, 0);

    for (int i = 0; i < 4; i++)
    {
        if (combinedAdvice.friction[i].active)
        {
            btVector3 f = combinedAdvice.friction[i].force;
            btVector3 p = combinedAdvice.friction[i].offset;

            //if (p.length() > 500.0f)
            //  p = p + carCenter;

            if (f.length() > MAX_PHYSICS_FORCE)
                f = f.normalized() * MAX_PHYSICS_FORCE;

            // Linear force: unchanged.
            m_carBody->applyCentralForce(f);

            const btMatrix3x3 &basis = tr.getBasis();

            const btVector3 physicalTorque = p.cross(f);

            const btVector3 localOffset = basis.transpose() * p;
            const btVector3 localForce = basis.transpose() * f;

            const btScalar front = m_vehicle.Offset_Z_Front;
            const btScalar rear = m_vehicle.Offset_Z_Back;

            btScalar effectiveZ;

            effectiveZ = localOffset.z();

            btVector3 localTorque = basis.transpose() * physicalTorque;

            const btScalar effectiveYaw =
                effectiveZ * localForce.x() -
                localOffset.x() * localForce.z();

            localTorque.setY(effectiveYaw);

            const btVector3 appliedWorldTorque = basis * localTorque;

            debugTyreTorqueSum += appliedWorldTorque;
            debugTyreForceSum += f;

            m_carBody->applyTorque(appliedWorldTorque);

            if (physicsDebug)
            {
                const btVector3 physicalLocal =
                    basis.transpose() * physicalTorque;

                char dbg[640];

                snprintf(dbg, sizeof(dbg),
                         "[PZ][BULLET-IN][W%d] "
                         "pLocal=(%.4f,%.4f,%.4f) "
                         "FLocal=(%.3f,%.3f,%.3f) "
                         "TphysLocal=(%.3f,%.3f,%.3f) "
                         "TeffYaw=%.3f TappliedYaw=%.3f\n",
                         i,
                         localOffset.x(), localOffset.y(), localOffset.z(),
                         localForce.x(), localForce.y(), localForce.z(),
                         physicalLocal.x(), physicalLocal.y(), physicalLocal.z(),
                         effectiveYaw, localTorque.y());

                OutputDebugStringA(dbg);
            }
        }
    }

    // ROLL STIFFNESS
    // ---------------------------------------------------------

    const btMatrix3x3 &rollBasis = tr.getBasis();

    // World up in chassis-local coordinates.
    const btVector3 localUp =
        rollBasis.transpose() * btVector3(0.0f, 1.0f, 0.0f);

    // Roll angle in radians.
    const btScalar rollAngle =
        btAtan2(localUp.x(), localUp.y());

    // Restoring torque around the chassis Z axis.
    const btScalar rollTorque =
        m_vehicle.rollStiffness * rollAngle;

    const btVector3 localRollTorque(
        0.0f,
        0.0f,
        rollTorque);

    m_carBody->applyTorque(rollBasis * localRollTorque);

    if (speedKmh < 1.0f && inputs.throttle < 0.1f && inputs.brake < 0.1f)
    {
        m_carBody->setLinearVelocity(btVector3(0, 0, 0));
    }
    else
    {
        m_carBody->setDamping(0.0f, 0.1f);
    }

    btVector3 velocity = m_carBody->getLinearVelocity();
    float speed = velocity.length();

    if (speed > 0.1f)
    {
        constexpr float airDensity = 1.225f;
        float dynamicPressure = 0.5f * airDensity * speed * speed;
        constexpr float referenceBodyHeight = 1.30f;

        float bodyHeightDragMultiplier =
            m_vehicle.bodyHeight / referenceBodyHeight;

        float dragMagnitude =
            dynamicPressure * m_vehicle.dragCoefficient * bodyHeightDragMultiplier;
        btVector3 dragForce = -velocity.normalized() * dragMagnitude;
        m_carBody->applyCentralForce(dragForce);
        g_DebugTelemetry.dragMagnitude = dragMagnitude;
        constexpr float referenceRideHeight = 0.70f;
        constexpr float rideHeightSensitivity = 0.75f;

        float rideHeightDelta =
            referenceRideHeight - m_vehicle.suspensionRestLength;

        float aeroEfficiency = std::clamp(
            1.0f + rideHeightDelta * rideHeightSensitivity,
            0.50f, 1.25f);

        float frontDownforce = dynamicPressure * m_vehicle.frontDownforceCoeff * aeroEfficiency;
        float rearDownforce =  dynamicPressure * m_vehicle.rearDownforceCoeff * aeroEfficiency;

        btVector3 downDir = tr.getBasis().getColumn(1) * -1.0f;
        btVector3 frontPos = tr.getBasis() * btVector3(0, 0, 2.35f);
        btVector3 rearPos = tr.getBasis() * btVector3(0, 0, -1.60f);

        m_carBody->applyForce(downDir * frontDownforce, frontPos);
        m_carBody->applyForce(downDir * rearDownforce, rearPos);

        g_DebugTelemetry.frontDownforce = frontDownforce;
        g_DebugTelemetry.rearDownforce = rearDownforce;
        g_DebugTelemetry.downforceMagnitude = frontDownforce + rearDownforce;
    }

    // Sample the complete accumulated torque BEFORE Bullet integrates the step.
    const btVector3 debugTotalTorqueBeforeStep = m_carBody->getTotalTorque();
    const btMatrix3x3 debugBasisBefore = m_carBody->getWorldTransform().getBasis();
    const btVector3 debugLocalOmegaBefore = debugBasisBefore.transpose() * debugAngularBefore;
    const btVector3 debugLocalTyreTorque = debugBasisBefore.transpose() * debugTyreTorqueSum;
    const btVector3 debugLocalTotalTorque = debugBasisBefore.transpose() * debugTotalTorqueBeforeStep;

    if (m_dynamicsWorld)
    {

        //    m_debugDrawer.lines.clear();
        //m_dynamicsWorld->debugDrawWorld();

        //m_dynamicsWorld->debugDrawObject();
        m_dynamicsWorld->stepSimulation(fixedDt, 0);
    }

    // CHASSIS CONTACT TELEMETRY
    // 0 = no contact
    // 1 = track contact
    // 3 = other object contact

    float chassisContactType = 0.0f;

    if (m_dynamicsWorld)
    {
        btDispatcher *dispatcher = m_dynamicsWorld->getDispatcher();

        const int manifoldCount = dispatcher->getNumManifolds();

        for (int i = 0; i < manifoldCount; ++i)
        {
            btPersistentManifold *manifold =
                dispatcher->getManifoldByIndexInternal(i);

            const btCollisionObject *bodyA =
                static_cast<const btCollisionObject *>(manifold->getBody0());

            const btCollisionObject *bodyB =
                static_cast<const btCollisionObject *>(manifold->getBody1());

            // Only examine contacts involving our car.
            if (bodyA != m_carBody && bodyB != m_carBody)
                continue;

            const btCollisionObject *otherBody =
                (bodyA == m_carBody) ? bodyB : bodyA;

            // A manifold may exist without an actual touching contact.
            bool hasContact = false;

            for (int j = 0; j < manifold->getNumContacts(); ++j)
            {
                const btManifoldPoint &point =
                    manifold->getContactPoint(j);

                if (point.getDistance() <= 0.0f)
                {
                    hasContact = true;
                    break;
                }
            }

            if (!hasContact)
                continue;

            bool isTrack = false;

            for (const btRigidBody *trackBody : m_trackBodies)
            {
                if (otherBody == trackBody)
                {
                    isTrack = true;
                    break;
                }
            }

            if (isTrack)
            {
                chassisContactType = 1.0f;
                break; // Track takes priority.
            }

            chassisContactType = 3.0f;
        }
    }

    g_DebugTelemetry.chassisContactType = chassisContactType;

    if (physicsDebug)
    {
        const btVector3 debugAngularAfter = m_carBody->getAngularVelocity();
        const btVector3 debugLocalOmegaAfter = debugBasisBefore.transpose() * debugAngularAfter;
        const btVector3 debugDeltaOmega = debugLocalOmegaAfter - debugLocalOmegaBefore;
        const btVector3 debugOtherTorque = debugLocalTotalTorque - debugLocalTyreTorque;
        const btVector3 debugInvInertiaLocal = m_carBody->getInvInertiaDiagLocal();
        char dbg[800];
        snprintf(dbg, sizeof(dbg),
                 "[PZ][BULLET-STEP] tick=%llu dt=%.7f speed=%.2f steer=%.6f "
                 "yawBeforeLocal=%.7f yawAfterLocal=%.7f dYaw=%.7f "
                 "tyreYawNm=%.3f totalYawNm=%.3f otherYawNm=%.3f "
                 "invIy=%.8f expectedYawDeltaSimple=%.7f "
                 "omegaBeforeLocal=(%.5f,%.5f,%.5f) "
                 "omegaAfterLocal=(%.5f,%.5f,%.5f)\n",
                 physicsDebugTick, fixedDt, speedKmh, inputs.steering,
                 debugLocalOmegaBefore.y(), debugLocalOmegaAfter.y(), debugDeltaOmega.y(),
                 debugLocalTyreTorque.y(), debugLocalTotalTorque.y(), debugOtherTorque.y(),
                 debugInvInertiaLocal.y(), debugLocalTotalTorque.y() * debugInvInertiaLocal.y() * fixedDt,
                 debugLocalOmegaBefore.x(), debugLocalOmegaBefore.y(), debugLocalOmegaBefore.z(),
                 debugLocalOmegaAfter.x(), debugLocalOmegaAfter.y(), debugLocalOmegaAfter.z());
        OutputDebugStringA(dbg);
    }

    m_telemetryRecorder.Record(fixedDt, inputs);
}

void PhysicsEngine::Cleanup()
{
    for (auto body : m_trackBodies)
    {
        if (m_dynamicsWorld)
            m_dynamicsWorld->removeRigidBody(body);
        delete body;
    }
    m_trackBodies.clear();

    if (m_dynamicsWorld)
    {
        if (m_carBody)
        {
            m_dynamicsWorld->removeRigidBody(m_carBody);
            delete m_carBody;
            m_carBody = nullptr;
        }

        if (m_groundBody)
        {
            m_dynamicsWorld->removeRigidBody(m_groundBody);
            delete m_groundBody;
            m_groundBody = nullptr;
        }
    }

    for (auto ms : m_motionStates)
    {
        delete ms;
    }
    m_motionStates.clear();

    delete m_dynamicsWorld;
    m_dynamicsWorld = nullptr;
    delete m_solver;
    m_solver = nullptr;
    delete m_broadphase;
    m_broadphase = nullptr;
    delete m_dispatcher;
    m_dispatcher = nullptr;
    delete m_collisionConfig;
    m_collisionConfig = nullptr;
    
    for (auto shape : m_collisionShapes)
    {
        if (shape->getShapeType() == TRIANGLE_MESH_SHAPE_PROXYTYPE)
        {
            auto meshShape = static_cast<btBvhTriangleMeshShape *>(shape);
            delete meshShape->getTriangleInfoMap();
        }
        delete shape;
    }
    m_collisionShapes.clear();
}