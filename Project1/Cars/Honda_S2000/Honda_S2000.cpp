
#include "Honda_S2000.h"
#include "../TyreCompounds.h"

VehicleDefinition S2000::CreateDefinition()
{
    VehicleDefinition car;

    // ---------------------------------------------------------
    // 1. Mass / chassis - Honda S2000 '04
    // ---------------------------------------------------------
    car.mass = 1062.0f;
    car.frontWeightDistribution = 0.50f;
    car.yawInertiaScale = 1.10f;
    car.pitchInertiaScale = 1.10f;
    car.rollInertiaScale = 1.10f;
    car.yawDamping = 2000.0f;
    car.bodyLength = 4.135f;
    car.bodyHeight = 1.285f;

    car.Offset_X = 0.745f;
    car.Offset_Y = 0.13f;
    car.Offset_Z_Front = 1.200f;
    car.Offset_Z_Back = 1.200f;
    car.Offset_Z = car.Offset_Z_Front + car.Offset_Z_Back;

    car.wheelOffsets[0] = btVector3(-car.Offset_X, -car.Offset_Y,  car.Offset_Z_Front);
    car.wheelOffsets[1] = btVector3( car.Offset_X, -car.Offset_Y,  car.Offset_Z_Front);
    car.wheelOffsets[2] = btVector3(-car.Offset_X, -car.Offset_Y, -car.Offset_Z_Back);
    car.wheelOffsets[3] = btVector3( car.Offset_X, -car.Offset_Y, -car.Offset_Z_Back);

    car.understeerModifier = 0.25f;
    //car.frontGripModifier = 1.00f;
    //car.rearGripModifier = 1.02f;

    car.frontGripModifier = 1.07f;
    car.rearGripModifier = 1.07f;

    car.OppositeSlip = 0.0f;
    // ---------------------------------------------------------
    // 2. Aero
    // ---------------------------------------------------------
    car.dragCoefficient = 0.750f;
    car.frontDownforceCoeff = 0.040f;
    car.rearDownforceCoeff = 0.080f;

    // ---------------------------------------------------------
    // 3. Engine - 2.0L naturally aspirated F20C
    // ---------------------------------------------------------
    car.engine.idleRPM = 1000.0f;
    car.engine.redlineRPM = 9000.0f;
    car.engine.limiterRPM = 9200.0f;
    car.engine.maxTorque = 218.0f;
    car.engineBrakeTorque = 80.0f;

    car.engine.torqueCurveCount = 10;
    car.engine.torqueCurve[0] = { 1000.0f, 0.45f };
    car.engine.torqueCurve[1] = { 2000.0f, 0.62f };
    car.engine.torqueCurve[2] = { 3000.0f, 0.75f };
    car.engine.torqueCurve[3] = { 4000.0f, 0.82f };
    car.engine.torqueCurve[4] = { 5000.0f, 0.85f };
    car.engine.torqueCurve[5] = { 6000.0f, 0.94f };
    car.engine.torqueCurve[6] = { 7500.0f, 1.00f };
    car.engine.torqueCurve[7] = { 8300.0f, 0.97f };
    car.engine.torqueCurve[8] = { 9000.0f, 0.87f };
    car.engine.torqueCurve[9] = { 9200.0f, 0.82f };

    // ---------------------------------------------------------
    // 4. Gearbox / drivetrain
    // ---------------------------------------------------------
    car.frontTorqueDistribution = 0.0f;
    car.rearTorqueDistribution = 1.0f;

    car.gearbox.finalDrive = 4.10f;
    car.gearbox.gearCount = 6;
    car.gearbox.gearRatios[0] = -3.133f;
    car.gearbox.gearRatios[1] =  0.000f;
    car.gearbox.gearRatios[2] =  3.133f;
    car.gearbox.gearRatios[3] =  2.045f;
    car.gearbox.gearRatios[4] =  1.481f;
    car.gearbox.gearRatios[5] =  1.161f;
    car.gearbox.gearRatios[6] =  0.970f;
    car.gearbox.gearRatios[7] =  0.810f;
    car.gearbox.gearRatios[8] =  0.000f;

    // ---------------------------------------------------------
    // 5. Differential
    // ---------------------------------------------------------
    car.lockStrength = 35.0f;
    car.preload = 45.0f;
    car.diffMaxLockTorque = 220.0f;
    car.diffLoadBiasStrength = 180.0f;
    car.diffMaxLoadBiasTorque = 90.0f;

    // ---------------------------------------------------------
    // 6. Steering / response
    // ---------------------------------------------------------
    car.lowSpeedSteerAngle = 0.20f;
    car.highSpeedSteerAngle = 0.12f;
    car.loadResponseRate = 28.0f;
    car.slipResponseRate = 32.0f;
    car.loadTransferStrength = 0.85f;

    // ---------------------------------------------------------
    // 7. Brakes
    // ---------------------------------------------------------
    car.brakeBiasFront = 0.60f;
    car.brakeBiasRear = 0.40f;
    car.brakeTorqueStrength = 3400.0f;

    // ---------------------------------------------------------
    // 8. Suspension
    // ---------------------------------------------------------
    car.suspensionRestLength = 0.70f;
    car.frontARBStiffness = 4200.0f;
    car.rearARBStiffness = 3200.0f;
    car.suspension.frontSpringRate = 68600.0f;
    car.suspension.rearSpringRate = 78400.0f;

    car.suspension.frontSlowBump = 1100.0f;
    car.suspension.frontFastBump = 700.0f;
    car.suspension.frontFastBumpThreshold = 1.0f;
    car.suspension.frontRebound = 2100.0f;
    car.suspension.frontFastRebound = 1300.0f;
    car.suspension.frontFastReboundThreshold = 1.0f;

    car.suspension.rearSlowBump = 1000.0f;
    car.suspension.rearFastBump = 650.0f;
    car.suspension.rearFastBumpThreshold = 1.0f;
    car.suspension.rearRebound = 1900.0f;
    car.suspension.rearFastRebound = 1200.0f;
    car.suspension.rearFastReboundThreshold = 1.0f;

    car.suspension.bumpStopRate = 45000.0f;
    car.suspension.bumpStopStart = 0.80f;
    car.suspension.dampingScale = 1.00f;

    // ---------------------------------------------------------
    // 9. Tyres - 215/45 R17 front, 245/40 R17 rear
    // ---------------------------------------------------------
    ApplyTyreCompound(car.frontTyres, TyreCompound::S3_SportsSoft);
    ApplyTyreCompound(car.rearTyres, TyreCompound::S3_SportsSoft);

    car.frontTyres.staticCamber = -1.1f;
    car.frontTyres.camberGripStrength = 0.06f;
    car.frontTyres.CamberGain = -8.0f;
    car.frontTyres.wheelRadius = 0.31265f;
    car.frontTyres.frontWheelInertia = 1.20f;
    car.frontTyres.tyreWidth = 0.215f;

    car.rearTyres.tyreWidth = 0.245f;
    car.rearTyres.staticCamber = -1.4f;
    car.rearTyres.camberGripStrength = 0.06f;
    car.rearTyres.CamberGain = -10.0f;
    car.rearTyres.wheelRadius = 0.31390f;
    car.rearTyres.rearWheelInertia = 1.30f;

    // ---------------------------------------------------------
    // 10. Audio
    // ---------------------------------------------------------
    car.audio.basePath = "C:\\Users\\Void\\Documents\\GitHub\\Game-Engine-DX11-Playground\\Project1\\Cars\\Honda_S2000\\sounds\\";

    car.audio.idle = "1 EngA_01109.wav";
    car.audio.lowOn = "5 EngA_03423.wav";
    car.audio.midOn = "9 EngA_05271.wav";
    car.audio.highOn = "12 EngA_07013.wav";
    car.audio.topFull = "15 EngA_08907.wav";
    car.audio.limiter = "15 EngA_08907.wav";

    car.audio.transmission = "Ferruccio_trans.wav";
    car.audio.gearUp = "gearup.wav";
    car.audio.gearDown = "geardn.wav";
    car.audio.tyreRolling = "sfc_asphalt_dry_roll_fast_wheela.wav";
    car.audio.tyreSkid = "skid_asphalt_lat_3.wav";
    car.audio.wind = "wind.wav";

    car.audio.idleRPM = 1109.0f;
    car.audio.lowRPM = 3423.0f;
    car.audio.midRPM = 5271.0f;
    car.audio.highRPM = 7013.0f;
    car.audio.topRPM = 8907.0f;

    car.audio.idleWidth = 1800.0f;
    car.audio.lowWidth = 2400.0f;
    car.audio.midWidth = 2000.0f;
    car.audio.highWidth = 2000.0f;
    car.audio.topWidth = 2000.0f;

    return car;
}

CameraDefinition S2000::CreateCameraDefinition()
{
    CameraDefinition camera;

    camera.chaseHeight = 3.0f;
    camera.chaseDistance = -32.0f;
    camera.chasePitchDeg = 15.0f;

    camera.roofHeight = 1.0f;
    camera.roofDistance = -2.0f;
    camera.roofPitchDeg = 0.0f;

    camera.bumperHeight = 0.7f;
    camera.bumperDistance = 1.7f;
    camera.bumperPitchDeg = 5.0f;

    camera.cockpitHeight = 0.3f;
    camera.cockpitDistance = -2.0f;
    camera.cockpitPitchDeg = 5.0f;
    camera.cockpitOffsetX = -0.3f;
    camera.cockpitOffsetY = 0.0f;
    camera.cockpitOffsetZ = 0.0f;

    return camera;
}
