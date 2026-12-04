#include "Mazda_MX5.h"

VehicleDefinition Mx5::CreateDefinition()
{
    VehicleDefinition car;

    // ---------------------------------------------------------
    // 1. Mass / chassis - Global MX-5 Cup ND-inspired baseline
    // ---------------------------------------------------------
    // 1008 kg is a reference race weight including driver.
    car.mass = 1008.0f;
    car.frontWeightDistribution = 0.52f; // Initial estimate; tune against handling
    car.yawInertiaScale = 1.10f;
    car.pitchInertiaScale = 1.10f;
    car.rollInertiaScale = 1.10f;
    car.yawDamping = 2000.0f;
    car.bodyLength = 3.911f;
    car.bodyHeight = 1.235f;

    // Track and wheelbase are approximate; check wheel alignment in-game.
    car.Offset_X = 0.72f;
    car.Offset_Y = 0.13f;
    car.Offset_Z_Front = 1.180f;
    car.Offset_Z_Back = 1.131f;
    car.Offset_Z = car.Offset_Z_Front + car.Offset_Z_Back; // 2.311 m

    car.wheelOffsets[0] = btVector3(-car.Offset_X, -car.Offset_Y,  car.Offset_Z_Front);
    car.wheelOffsets[1] = btVector3( car.Offset_X, -car.Offset_Y,  car.Offset_Z_Front);
    car.wheelOffsets[2] = btVector3(-car.Offset_X, -car.Offset_Y, -car.Offset_Z_Back);
    car.wheelOffsets[3] = btVector3( car.Offset_X, -car.Offset_Y, -car.Offset_Z_Back);


    car.understeerModifier = 0.25f;
    //car.frontGripModifier = ? ;
    //car.rearGripModifier = ? ;
    car.OppositeSlip = 0.0f;

    // ---------------------------------------------------------
    // 2. Aero - approximate coefficients for the current model
    // ---------------------------------------------------------
    car.dragCoefficient = 0.750f;
    car.frontDownforceCoeff = 0.040f;
    car.rearDownforceCoeff = 0.080f;

    // ---------------------------------------------------------
    // 3. Engine - 2.0L naturally aspirated, Cup-inspired
    // ---------------------------------------------------------
    car.engine.idleRPM = 850.0f;
    car.engine.redlineRPM = 7400.0f;
    car.engine.limiterRPM = 7500.0f;
    car.engine.maxTorque = 204.0f;
    car.engineBrakeTorque = 70.0f;

    // Normalized torque curve, approximated for a broad NA powerband.
    // At 7000 RPM, 0.84 * 204 Nm corresponds to ~168 bhp.
    // The actual power output depends on your engine torque calculation.
    car.engine.torqueCurveCount = 8;
    car.engine.torqueCurve[0] = { 1000.0f, 0.48f };
    car.engine.torqueCurve[1] = { 2000.0f, 0.70f };
    car.engine.torqueCurve[2] = { 3000.0f, 0.88f };
    car.engine.torqueCurve[3] = { 4000.0f, 1.00f };
    car.engine.torqueCurve[4] = { 5000.0f, 0.97f };
    car.engine.torqueCurve[5] = { 6000.0f, 0.94f };
    car.engine.torqueCurve[6] = { 7000.0f, 0.89f };
    car.engine.torqueCurve[7] = { 7500.0f, 0.80f };

    // ---------------------------------------------------------
    // 4. Gearbox / drivetrain
    // ---------------------------------------------------------
    car.frontTorqueDistribution = 0.0f;
    car.rearTorqueDistribution = 1.0f;

    // Six forward gears. These are provisional sequential ratios,
    // NOT verified Sadev MX-5 Cup homologation ratios.
    // Assumed indexing: [0] reverse, [1] neutral, [2..7] gears 1..6.
    // Confirm gearbox.gearCount semantics in your drivetrain code.
    car.gearbox.finalDrive = 4.10f;
    car.gearbox.gearCount = 6;
    car.gearbox.gearRatios[0] = -3.50f;
    car.gearbox.gearRatios[1] =  0.00f;
    car.gearbox.gearRatios[2] =  2.60f;
    car.gearbox.gearRatios[3] =  1.95f;
    car.gearbox.gearRatios[4] =  1.55f;
    car.gearbox.gearRatios[5] =  1.27f;
    car.gearbox.gearRatios[6] =  1.08f;
    car.gearbox.gearRatios[7] =  0.93f;
    car.gearbox.gearRatios[8] =  0.00f;

    // ---------------------------------------------------------
    // 5. Differential - model-specific initial tuning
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
    car.brakeTorqueStrength = 7500.0f;
    

    // ---------------------------------------------------------
    // 8. Suspension - retain stable baseline pending track tests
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
    // 9. Tyres - preserve known-working model behavior
    // ---------------------------------------------------------

    ApplyTyreCompound(car.frontTyres, TyreCompound::R3_RacingMedium);
    ApplyTyreCompound(car.rearTyres, TyreCompound::R3_RacingMedium);
    car.frontTyres.staticCamber = -1.1f;
    car.frontTyres.camberGripStrength = 0.06f;
    car.frontTyres.CamberGain = -8.0f;
    car.frontTyres.wheelRadius = 0.302f;
    car.frontTyres.frontWheelInertia = 1.10f;
    car.frontTyres.tyreWidth = 0.215f;

    car.rearTyres.tyreWidth = 0.215f;
    car.rearTyres.staticCamber = -1.4f;
    car.rearTyres.camberGripStrength = 0.06f;
    car.rearTyres.CamberGain = -10.0f;
    car.rearTyres.wheelRadius = 0.302f;
    car.rearTyres.rearWheelInertia = 1.15f;

    // ---------------------------------------------------------
    // 10. Audio - preserved from your original configuration
    // ---------------------------------------------------------
    car.audio.basePath = "C:\\Users\\Void\\Documents\\GitHub\\Game-Engine-DX11-Playground\\Project1\\Cars\\Mazda_MX5\\sounds\\";
    car.audio.idle = "kunos miata idle 850.wav";
    car.audio.lowOn = "miata straightpipe acc 2893.wav";
    car.audio.midOn = "miata straightpipe acc2 4341.wav";
    car.audio.highOn = "turbo miata on 5212.wav";
    car.audio.topFull = "turbo miata on 5907.wav";
    car.audio.limiter = "Miata Straightpipe limiter long loop.wav";
    car.audio.transmission = "transmission.wav";
    car.audio.gearUp = "gearupEXT.wav";
    car.audio.gearDown = "geardnEXT.wav";
    car.audio.tyreRolling = "tyre_rolling.wav";
    car.audio.tyreSkid = "skid_ext_mono.wav";
    car.audio.wind = "wind.wav";

    car.audio.idleRPM = 900.0f;
    car.audio.lowRPM = 2900.0f;
    car.audio.midRPM = 4340.0f;
    car.audio.highRPM = 5210.0f;
    car.audio.topRPM = 6900.0f;
    car.audio.idleWidth = 1200.0f;
    car.audio.lowWidth = 1800.0f;
    car.audio.midWidth = 1600.0f;
    car.audio.highWidth = 1200.0f;
    car.audio.topWidth = 1000.0f;

    return car;
}

CameraDefinition Mx5::CreateCameraDefinition()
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
