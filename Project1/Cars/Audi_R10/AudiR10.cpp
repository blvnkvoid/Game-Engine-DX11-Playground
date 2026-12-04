#include "AudiR10.h"

VehicleDefinition R10::CreateDefinition()
{
    VehicleDefinition car;

    // ---------------------------------------------------------
    // 1. Mass / chassis
    // ---------------------------------------------------------
    car.mass = 925.0f;
    car.frontWeightDistribution = 0.46f;
    car.yawInertiaScale = 1.0f;
    car.pitchInertiaScale = 1.0f;
    car.rollInertiaScale = 1.0f;
    car.yawDamping = 6000.0f;
    car.bodyHeight = 1.03f;
    car.bodyLength = 4.65f;
    car.Offset_X = 0.96f;
    car.Offset_Y = 0.14f;
    car.Offset_Z_Front = 1.52f;
    car.Offset_Z_Back = 1.48f;
    car.Offset_Z = car.Offset_Z_Front + car.Offset_Z_Back;

    car.wheelOffsets[0] = btVector3(-(car.Offset_X), -(car.Offset_Y), car.Offset_Z_Front);
    car.wheelOffsets[1] = btVector3(car.Offset_X, -(car.Offset_Y), car.Offset_Z_Front);
    car.wheelOffsets[2] = btVector3(-(car.Offset_X), -(car.Offset_Y), -(car.Offset_Z_Back));
    car.wheelOffsets[3] = btVector3(car.Offset_X, -(car.Offset_Y), -(car.Offset_Z_Back));

    car.frontGripModifier = 1.03f;
    car.rearGripModifier = 1.05f;
    car.understeerModifier = 0.25f;

    car.OppositeSlip = 0.0f;

    // ---------------------------------------------------------
    // 2. Aero
    // ---------------------------------------------------------
    car.dragCoefficient = 0.880f;
    car.frontDownforceCoeff = 1.400f;
    car.rearDownforceCoeff = 2.100f;

    // ---------------------------------------------------------
    // 3. Engine
    // ---------------------------------------------------------
    car.engine.idleRPM = 900.0f;
    car.engine.redlineRPM = 5000.0f;
    car.engine.limiterRPM = 5200.0f;
    car.engine.maxTorque = 1200.0f;
    car.engineBrakeTorque = 180.0f;

    car.engine.torqueCurveCount = 8;
    car.engine.torqueCurve[0] = {900.0f, 0.40f};
    car.engine.torqueCurve[1] = {1500.0f, 0.75f};
    car.engine.torqueCurve[2] = {2000.0f, 0.95f};
    car.engine.torqueCurve[3] = {2500.0f, 1.00f};
    car.engine.torqueCurve[4] = {3500.0f, 0.99f};
    car.engine.torqueCurve[5] = {4000.0f, 0.97f};
    car.engine.torqueCurve[6] = {4500.0f, 0.85f};
    car.engine.torqueCurve[7] = {5000.0f, 0.70f};

    // ---------------------------------------------------------
    // 4. Gearbox / drivetrain
    // ---------------------------------------------------------
    car.frontTorqueDistribution = 0.0f;
    car.rearTorqueDistribution = 1.0f;

    car.gearbox.finalDrive = 3.00f;
    car.gearbox.gearCount = 6;

    car.gearbox.gearRatios[0] = -3.10f;
    car.gearbox.gearRatios[1] = 0.00f;
    car.gearbox.gearRatios[2] = 2.10f;
    car.gearbox.gearRatios[3] = 1.48f;
    car.gearbox.gearRatios[4] = 1.14f;
    car.gearbox.gearRatios[5] = 0.88f;
    car.gearbox.gearRatios[6] = 0.65f;
    car.gearbox.gearRatios[7] = 0.00f;
    car.gearbox.gearRatios[8] = 0.00f;

    // ---------------------------------------------------------
    // 5. Differential
    // ---------------------------------------------------------
    car.lockStrength = 140.0f;
    car.preload = 260.0f;
    car.diffMaxLockTorque = 1050.0f;
    car.diffLoadBiasStrength = 850.0f;
    car.diffMaxLoadBiasTorque = 420.0f;

    // ---------------------------------------------------------
    // 6. Steering / response
    // ---------------------------------------------------------
    car.lowSpeedSteerAngle = 0.20f;
    car.highSpeedSteerAngle = 0.12f;

    car.loadResponseRate = 48.0f;
    car.slipResponseRate = 58.0f;
    car.loadTransferStrength = 0.80f;

    // ---------------------------------------------------------
    // 7. Brakes
    // ---------------------------------------------------------
    car.brakeBiasFront = 0.59f;
    car.brakeBiasRear = 0.41f;
    car.brakeTorqueStrength = 12000.0f;

    // ---------------------------------------------------------
    // 8. Suspension
    // ---------------------------------------------------------
    car.suspensionRestLength = 0.40f;

    car.frontARBStiffness = 15000.0f;
    car.rearARBStiffness = 13000.0f;

    car.suspension.frontSpringRate = 110000.0f;
    car.suspension.rearSpringRate = 125000.0f;

    car.suspension.frontSlowBump = 4500.0f;
    car.suspension.frontFastBump = 2900.0f;
    car.suspension.frontFastBumpThreshold = 0.10f;
    car.suspension.frontRebound = 7000.0f;
    car.suspension.frontFastRebound = 4500.0f;
    car.suspension.frontFastReboundThreshold = 0.12f;

    car.suspension.rearSlowBump = 5000.0f;
    car.suspension.rearFastBump = 3200.0f;
    car.suspension.rearFastBumpThreshold = 0.10f;
    car.suspension.rearRebound = 7800.0f;
    car.suspension.rearFastRebound = 5000.0f;
    car.suspension.rearFastReboundThreshold = 0.12f;

    car.suspension.bumpStopRate = 240000.0f;
    car.suspension.bumpStopStart = 0.75f;
    car.suspension.dampingScale = 0.85f;


    // ---------------------------------------------------------
    // 9. Tyres
    // ---------------------------------------------------------
    ApplyTyreCompound(car.frontTyres, TyreCompound::R3_RacingMedium);
    ApplyTyreCompound(car.rearTyres, TyreCompound::R3_RacingMedium);
    car.frontTyres.staticCamber = -2.8f;
    car.frontTyres.camberGripStrength = 0.10f;
    car.frontTyres.CamberGain = -18.0f;
    car.frontTyres.wheelRadius = 0.34f;
    car.frontTyres.frontWheelInertia = 1.35f;
    car.frontTyres.tyreWidth = 0.330f;

    car.rearTyres.tyreWidth = 0.370f;
    car.rearTyres.staticCamber = -3.1f;
    car.rearTyres.camberGripStrength = 0.10f;
    car.rearTyres.CamberGain = -20.0f;
    car.rearTyres.wheelRadius = 0.355f;
    car.rearTyres.rearWheelInertia = 1.55f;


    car.audio.basePath = "C:\\Users\\Void\\Documents\\GitHub\\Game-Engine-DX11-Playground\\Project1\\Cars\\Audi_R10\\sounds\\";

    car.audio.idle =
        "1 EngA_01076.wav";

    car.audio.lowOn =
        "3 EngA_01671.wav";

    car.audio.midOn =
        "7 EngA_03373.wav";

    car.audio.highOn =
        "11 EngA_05416.wav";

    car.audio.topFull =
        "15 EngA_08150.wav";

    car.audio.limiter =
        "V12NM_Aventador_HighBurb_08.wav";

    car.audio.transmission =
        "transmission.wav";

    car.audio.gearUp =
        "shifting loud.wav";

    car.audio.gearDown =
        "shifting loud4.wav";

    car.audio.tyreRolling =
        "roadnoisedamplow1.wav";

    car.audio.tyreSkid =
        "skid_asphalt_lat_2_1.wav";

    car.audio.wind =
        "wind.wav";

    car.audio.idleRPM = 1076.0f;
    car.audio.lowRPM = 1671.0f;
    car.audio.midRPM = 3373.0f;
    car.audio.highRPM = 5416.0f;
    car.audio.topRPM = 8150.0f;

    car.audio.idleWidth = 900.0f;
    car.audio.lowWidth = 1100.0f;
    car.audio.midWidth = 1700.0f;
    car.audio.highWidth = 1900.0f;
    car.audio.topWidth = 1600.0f;
    return car;
}

CameraDefinition R10::CreateCameraDefinition()
{
    CameraDefinition camera;

    camera.chaseHeight = 3.0f;
    camera.chaseDistance = -32.0f;
    camera.chasePitchDeg = 15.0f;

    camera.roofHeight = 1.0f;
    camera.roofDistance = -3.0f;
    camera.roofPitchDeg = 0.0f;

    camera.bumperHeight = 0.7f;
    camera.bumperDistance = 2.2f;
    camera.bumperPitchDeg = 5.0f;

    camera.cockpitHeight = 0.20f;
    camera.cockpitDistance = -0.0f;
    camera.cockpitPitchDeg = 5.0f;

    camera.cockpitOffsetX = -0.2f;
    camera.cockpitOffsetY = 0.0f;
    camera.cockpitOffsetZ = 0.0f;


    return camera;
}