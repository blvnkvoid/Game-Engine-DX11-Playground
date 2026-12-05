#pragma once
#include "Suspension.h"
#include "../Cars/Audi_R8_LMS/AudiR8.h"
#include "../Cars/Porsche_911_Carrera_S/Porsche911.h"
#include "../Cars/Honda_Civic_EG6/Civic.h"
#include <bullet/btBulletDynamicsCommon.h>
#include <bullet/BulletCollision/CollisionDispatch/btInternalEdgeUtility.h>
#include "../UI/TrackTiming.h"
#include "TelemetryRecorder.h"
#include "Wheel.h"
#include "BulletDebugDrawer.h"
#include "TorqueManager.h"
#include "Brakes.h"
#include "Tyres.h"

#pragma warning(push)
#pragma warning(disable : 26451) // Arithmetic overflow (the one you just found)
#pragma warning(disable : 26495) // Uninitialized member variable
#pragma warning(disable : 26812) // Prefer 'enum class' over 'enum'
#pragma warning(disable : 4099)  // Type name first seen using 'class' now seen using 'struct'
#pragma warning(disable : 4244)  // Conversion from 'double' to 'btScalar', possible loss of data
#pragma warning(disable : 26439) // This kind of function may not throw. Declare it 'noexcept'
#pragma warning(pop)

class PhysicsEngine
{
  public:
    PhysicsEngine();
    ~PhysicsEngine()
    {
        Cleanup();
    }
    void Initialize();
    void CreatePhysicsWorld();
    void Cleanup();
    void ResetCar();
    void GetCarTransform(btTransform &outTrans);
    void AddTriangleMeshCollider(const std::vector<SharedVertex> &vertices, const std::vector<UINT> &indices);
    void Update(float deltaTime, SharedVehicleInputs inputs);
    void RequestReset()
    {
        m_needsReset = true;
    }
    bool m_needsReset = false;
    void SetVehicleDefinition(const VehicleDefinition &definition);
    void SetSuspension(Suspension *suspension);
    void TeleportCar(float x, float y, float z);
    void SetTrackTiming(const TrackTimingEntry &timing);
    void SetStartTransform(const btTransform &transform);
    bool CheckAndResetPassedStartMeta()
    {
        bool val = m_passedStartMeta;
        m_passedStartMeta = false;
        return val;
    }
    bool CheckAndResetPassedSector1()
    {
        bool val = m_passedSector1;
        m_passedSector1 = false;
        return val;
    }
    bool CheckAndResetPassedSector2()
    {
        bool val = m_passedSector2;
        m_passedSector2 = false;
        return val;
    }
    void ToggleTelemetryRecording(const std::string &filename)
    {
        m_telemetryRecorder.Toggle(filename);
    }
    bool IsTelemetryRecording() const
    {
        return m_telemetryRecorder.IsRecording();
    }
    btRigidBody *GetCarBody()
    {
        return m_carBody;
    }
    btDiscreteDynamicsWorld *GetDynamicsWorld()
    {
        return m_dynamicsWorld;
    }
    DirectX::XMMATRIX btTransformToXMMATRIX(const btTransform &worldTransform);
    btTransform m_startTransform;
    btVector3 ProjectToGround(const btVector3 &approximatePosition, float clearance = 0.6f) const;


    static bool CustomInternalEdgeCallback(
        btManifoldPoint &cp,
        const btCollisionObjectWrapper *colObj0Wrap,
        int partId0,
        int index0,
        const btCollisionObjectWrapper *colObj1Wrap,
        int partId1,
        int index1)
    {
        cp.m_combinedFriction = 0.01f;
        cp.m_combinedRestitution = 0.00f;

        return true;
    }


    struct CollisionMeshStorage
    {
        std::vector<SharedVertex> vertices;
        std::vector<UINT> indices;
    };

    std::vector<std::unique_ptr<CollisionMeshStorage>> m_collisionMeshStorage;

    struct GroundRayCallback
        : public btCollisionWorld::ClosestRayResultCallback
    {
        using ClosestRayResultCallback::ClosestRayResultCallback;

        btScalar addSingleResult(
            btCollisionWorld::LocalRayResult &rayResult,
            bool normalInWorldSpace) override
        {
            btVector3 normal = rayResult.m_hitNormalLocal;

            if (!normalInWorldSpace)
            {
                normal = rayResult.m_collisionObject
                             ->getWorldTransform()
                             .getBasis() *
                         normal;
            }

            // Ignore steep surfaces and keep searching.
            if (normal.y() < 0.70f)
                return 1.0f;

            return ClosestRayResultCallback::addSingleResult(
                rayResult, normalInWorldSpace);
        }
    };


    const std::vector<DebugLine> &GetDebugLines() const
    {
        return m_debugDrawer.lines;
    }

    bool GetGroundHeight(float x, float z, float &groundHeight) const;

    void SetWheel(Wheel *wheel)
    {
        m_wheel = wheel;
    }

    void SetBrakes(Brakes *brakes)
    {
        m_brakes = brakes;
    }

    void SetTyres(Tyres *tyres)
    {
        m_tyres = tyres;
    }

    PhysicsAdvice CalculateDrivingForces(
        float throttle,
        float brake,
        const btTransform &tr,
        float currentSpeed,
        float deltaTime,
        const VehicleDefinition &definition);

    PhysicsAdvice CombinedForces(
        float steeringInput,
        const btTransform &tr,
        float currentSpeed,
        float carMass,
        float throttle,
        float brake,
        float deltaTime);

    void SetConfiguredVehicleDefinition(const VehicleDefinition &definition);

  private:
    btDefaultCollisionConfiguration *m_collisionConfig;
    btCollisionDispatcher *m_dispatcher;
    btBroadphaseInterface *m_broadphase;
    btSequentialImpulseConstraintSolver *m_solver;
    btDiscreteDynamicsWorld *m_dynamicsWorld;
    btRigidBody *m_carBody;
    btRigidBody *m_groundBody;
    Suspension *m_suspension;
    std::vector<btCollisionShape *> m_collisionShapes;
    std::vector<btDefaultMotionState *> m_motionStates;
    std::vector<btRigidBody *> m_trackBodies;
    std::vector<btStridingMeshInterface *> m_meshInterfaces;
    bool m_passedStartMeta = false;
    bool m_passedSector1 = false;
    bool m_passedSector2 = false;
    VehicleDefinition m_vehicle;
    TrackTimingEntry m_timing;
    void StepPhysics(float fixedDt, SharedVehicleInputs inputs);
    double m_physicsAccumulator = 0.0;
    TelemetryRecorder m_telemetryRecorder;

    BulletDebugDrawer m_debugDrawer;

    Wheel *m_wheel = nullptr;
    TorqueManager m_torqueManager;
    Brakes *m_brakes = nullptr;
    Tyres *m_tyres = nullptr;
    VehicleDefinition m_configuredVehicle;
    bool rWasPressed = false;

    bool CheckResetRequested();
};