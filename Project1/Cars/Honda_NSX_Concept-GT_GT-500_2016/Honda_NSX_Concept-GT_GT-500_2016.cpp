#include "Honda_NSX_Concept-GT_GT-500_2016.h"

VehicleDefinition NSX_GT500::CreateDefinition()
{
    VehicleDefinition car;

    // ---------------------------------------------------------
    // 1. Mass / chassis
    // ---------------------------------------------------------
    car.mass = 1100.0f;
    car.frontWeightDistribution = 0.50f;
    car.yawInertiaScale = 1.0f;
    car.pitchInertiaScale = 1.0f;
    car.rollInertiaScale = 1.0f;
    car.yawDamping = 0.0f;
    //car.rollStiffness = -40000.0f;
    car.bodyLength = 4.67f;
    car.bodyHeight = 1.21f;
    car.Offset_X = 0.95f;
    car.Offset_Y = 0.15f;
    //car.Offset_Z_Front = 1.914f;
    //car.Offset_Z_Back = 1.386f;

    car.Offset_Z_Front = 1.650f;
    car.Offset_Z_Back = 1.650f;

    car.Offset_Z = car.Offset_Z_Front + car.Offset_Z_Back;

    car.wheelOffsets[0] = btVector3(-(car.Offset_X), -(car.Offset_Y), car.Offset_Z_Front);
    car.wheelOffsets[1] = btVector3(car.Offset_X, -(car.Offset_Y), car.Offset_Z_Front);
    car.wheelOffsets[2] = btVector3(-(car.Offset_X), -(car.Offset_Y), -(car.Offset_Z_Back));
    car.wheelOffsets[3] = btVector3(car.Offset_X, -(car.Offset_Y), -(car.Offset_Z_Back));


    // ---------------------------------------------------------
    // 2. Aero
    // ---------------------------------------------------------
    car.dragCoefficient = 1.050f;
    car.frontDownforceCoeff = 1.250f;
    car.rearDownforceCoeff = 1.750f;

    // ---------------------------------------------------------
    // 3. Engine
    // ---------------------------------------------------------
    car.engine.idleRPM = 900.0f;
    car.engine.redlineRPM = 8500.0f;
    car.engine.limiterRPM = 8600.0f;
    car.engine.maxTorque = 650.0f;
    car.engineBrakeTorque = 140.0f;

    car.engine.torqueCurveCount = 6;
    car.engine.torqueCurve[0] = { 1000.0f, 0.30f };
    car.engine.torqueCurve[1] = { 2500.0f, 0.48f };
    car.engine.torqueCurve[2] = { 4500.0f, 0.78f };
    car.engine.torqueCurve[3] = { 6500.0f, 1.00f };
    car.engine.torqueCurve[4] = { 7800.0f, 0.96f };
    car.engine.torqueCurve[5] = { 8500.0f, 0.88f };

    // ---------------------------------------------------------
    // 4. Gearbox / drivetrain
    // ---------------------------------------------------------
    car.frontTorqueDistribution = 0.0f;
    car.rearTorqueDistribution = 1.0f;

    car.gearbox.finalDrive = 4.10f;
    car.gearbox.gearCount = 9;

    car.gearbox.gearRatios[0] = -3.91f;
    car.gearbox.gearRatios[1] = 0.00f;
    car.gearbox.gearRatios[2] = 3.10f;
    car.gearbox.gearRatios[3] = 2.25f;
    car.gearbox.gearRatios[4] = 1.72f;
    car.gearbox.gearRatios[5] = 1.37f;
    car.gearbox.gearRatios[6] = 1.12f;
    car.gearbox.gearRatios[7] = 0.93f;
    car.gearbox.gearRatios[8] = 0.78f;

    // ---------------------------------------------------------
    // 5. Differential
    // ---------------------------------------------------------
    car.lockStrength = 120.0f;
    car.preload = 180.0f;
    car.diffMaxLockTorque = 850.0f;
    car.diffLoadBiasStrength = 800.0f;
    car.diffMaxLoadBiasTorque = 350.0f;

    // ---------------------------------------------------------
    // 6. Steering / response
    // ---------------------------------------------------------
    car.lowSpeedSteerAngle = 0.20f;
    car.highSpeedSteerAngle = 0.12f;

    car.loadResponseRate = 45.0f;
    car.slipResponseRate = 55.0f;
    car.loadTransferStrength = 1.00f;

    // ---------------------------------------------------------
    // 7. Brakes
    // ---------------------------------------------------------
    car.brakeBiasFront = 0.60f;
    car.brakeBiasRear = 0.40f;
    car.brakeTorqueStrength = 5000.0f;
    car.brakeForceStrength = 7000.0f;

    // ---------------------------------------------------------
    // 8. Suspension
    // ---------------------------------------------------------
    car.suspensionRestLength = 0.6f;

    car.frontARBStiffness = 12000.0f;
    car.rearARBStiffness = 5500.0f;

    car.suspension.frontSpringRate = 52000.0f;
    car.suspension.rearSpringRate = 58000.0f;

    car.suspension.frontSlowBump = 2200.0f;
    car.suspension.frontFastBump = 1400.0f;
    car.suspension.frontFastBumpThreshold = 1.0f;
    car.suspension.frontRebound = 4200.0f;
    car.suspension.frontFastRebound = 2600.0f;
    car.suspension.frontFastReboundThreshold = 1.0f;

    car.suspension.rearSlowBump = 2600.0f;
    car.suspension.rearFastBump = 1700.0f;
    car.suspension.rearFastBumpThreshold = 1.0f;
    car.suspension.rearRebound = 5000.0f;
    car.suspension.rearFastRebound = 3100.0f;
    car.suspension.rearFastReboundThreshold = 1.0f;

    car.suspension.bumpStopRate = 80000.0f;
    car.suspension.bumpStopStart = 0.85f;
    car.suspension.dampingScale = 1.00f;

    // ---------------------------------------------------------
    // 9. Tyres
    // ---------------------------------------------------------

    ApplyTyreCompound(car.frontTyres, TyreCompound::R3_RacingMedium);
    ApplyTyreCompound(car.rearTyres, TyreCompound::R3_RacingMedium);
    car.frontTyres.staticCamber = -2.7f;
    car.frontTyres.camberGripStrength = 0.10f;
    car.frontTyres.CamberGain = -18.0f;
    car.frontTyres.wheelRadius = 0.34f;
    car.frontTyres.frontWheelInertia = 1.45f;
    car.frontTyres.tyreWidth = 0.300f;
    car.rearTyres.tyreWidth = 0.320f;
    car.rearTyres.staticCamber = -3.0f;
    car.rearTyres.camberGripStrength = 0.10f;
    car.rearTyres.CamberGain = -20.0f;
    car.rearTyres.wheelRadius = 0.345f;
    car.rearTyres.rearWheelInertia = 1.55f;


    car.audio.basePath = "C:\\Users\\Void\\Documents\\GitHub\\Game-Engine-DX11-Playground\\Project1\\Cars\\Honda_NSX_Concept-GT_GT-500_2016\\sounds\\";

    car.audio.idle =
        "BRZ Ext Front Idle.wav";

    car.audio.lowOn =
        "BRZ Ext Front Mid Coast.wav";

    car.audio.midOn =
        "BRZ Ext Front Mid Power.wav";

    car.audio.highOn =
        "BRZ Ext Front Hi Power.wav";

    car.audio.topFull =
        "BRZ Int Hi Power Shift.wav";

    car.audio.limiter =
        "500_limiter.wav";

    car.audio.transmission =
        "transmission.wav";

    car.audio.gearUp =
        "gear_up.wav";

    car.audio.gearDown =
        "gear_dn.wav";

    car.audio.tyreRolling =
        "road_roll_int.wav";

    car.audio.tyreSkid =
        "Skid.wav";

    car.audio.wind =
        "wind.wav";

    car.audio.idleRPM = 1372.0f;
    car.audio.lowRPM = 2761.0f;
    car.audio.midRPM = 4974.0f;
    car.audio.highRPM = 6686.0f;
    car.audio.topRPM = 8050.0f;

    car.audio.idleWidth = 1300.0f;
    car.audio.lowWidth = 1700.0f;
    car.audio.midWidth = 1900.0f;
    car.audio.highWidth = 1600.0f;
    car.audio.topWidth = 1600.0f;
    return car;
}

CameraDefinition NSX_GT500::CreateCameraDefinition()
{
    CameraDefinition camera;

    camera.chaseHeight = 3.0f;
    camera.chaseDistance = -32.0f;
    camera.chasePitchDeg = 15.0f;

    camera.roofHeight = 1.3f;
    camera.roofDistance = -1.3f;
    camera.roofPitchDeg = 0.0f;

    camera.bumperHeight = 0.7f;
    camera.bumperDistance = 3.2f;
    camera.bumperPitchDeg = 5.0f;

    camera.cockpitHeight = 0.25f;
    camera.cockpitDistance = -1.0f;
    camera.cockpitPitchDeg = 5.0f;

    camera.cockpitOffsetX = -0.25f;
    camera.cockpitOffsetY = 0.0f;
    camera.cockpitOffsetZ = 0.0f;

    return camera;
}