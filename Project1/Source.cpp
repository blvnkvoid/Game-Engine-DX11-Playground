#pragma warning(disable : 26812) // Prefer 'enum class' over 'enum'
#pragma warning(disable : 26451) // Arithmetic overflow
#include "Imgui/imgui.h"
#include "Imgui/imgui_impl_win32.h"
#include "Imgui/imgui_impl_dx11.h"
#pragma warning(pop)
#include <windows.h>
#include <DirectXMath.h>
#include "Graphics/GraphicsEngine.h"
#include "Scene/Camera.h"
#include "Scene/GameObject.h"
#include "Graphics/TextureManager.h"
#pragma warning(push)
#pragma warning(disable : 26451) 
#pragma warning(disable : 26495) 
#pragma warning(disable : 26812) 
#pragma warning(disable : 4099)  
#pragma warning(disable : 4244)  
#pragma warning(disable : 26439) 
#include <bullet/btBulletCollisionCommon.h>
#pragma warning(pop)
#include "Graphics/CarLoader.h"
#include <iostream>
#include "Scene/Scene.h"
#include "LogitechSteeringWheelLib.h"
#include "Input/Input.h"
#include "Physics/PhysicsEngine.h"  
#include "Graphics/MapLoader.h"
#include <string>
#include "SharedTypes.h"
#include "Physics/TorqueManager.h"
#include <bullet/btBulletDynamicsCommon.h>
#include "SharedVehicleTypes.h"
#include "Physics/VehicleTelemetry.h"
#include "UI/LapTimer.h"
#include "Audio/FmodManager.h" 
#include "Cars/CarSetup.h"
#include "Cars/CarUpgrades.h"
#include "UI/RacingHUD.h"
#include "Cars/VehicleAsset.h"
#include "Cars/VehicleRegistry.h"
#include "Tracks/TrackTable.h"		
#include "UI/MainMenu.h"
#include "Environment/EnvironmentDefinition.h"
#include "UI/TrackMenu.h"
#include "UI/Garage.h"
#include "UI/CarSetupMenu.h"
#include "DevConsole/DevConsole.h"
#include "Events/EventCarEntry.h"
#include "Events/EventDefinition.h"
#include "Events/EventRegistry.h"
#include "Events/ChampionshipDefinition.h"
#include "Events/EventSession.h"
#include "Events/RaceGrid.h"
#include "UI/Settings.h"
#include "UI/UIContext.h"
#include "Sky/SkyEngine.h"
#include "Sky/Sun.h"
#include "Sky/Clouds.h"
#include "Physics/Suspension.h"
#include "Physics/Wheel.h"
#include "Graphics/SharedMaterialLoader.h"
#include <tracy/Tracy.hpp>


using namespace DirectX;

XMVECTOR g_CameraPos = XMVectorSet(0.0f, 3.0f, -7.0f, 0.0f);
XMVECTOR currentUp = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
TelemetryData g_DebugTelemetry = { 0 };
FMODManager audio;
GraphicsEngine* engine = new GraphicsEngine();
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
MainMenu menu;
TrackMenu trackmenu;
Garage& garage = menu.GetGarage();
Upgrades& upgrades = menu.GetUpgrades();
CarSetupMenu& carsetup = menu.GetCarSetup();
DevConsole devConsole;
EventRegistry eventRegistry;
EventSession eventSession;
RaceGrid raceGrid;
Settings settings;
SkyEngine skyEngine;
Clouds clouds;
SharedSceneData sceneData;
SharedMaterialLoader loader;

TrackEntry* activeTrackEntry = nullptr;

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_DESTROY) { PostQuitMessage(0); return 0; }
    if (ImGui_ImplWin32_WndProcHandler(hWnd, message, wParam, lParam))
        return true;

    if (message == WM_KEYDOWN) {
        if (wParam == VK_ESCAPE) {
            if (menu.g_CurrentState == EngineState::GAMEPLAY) menu.g_CurrentState = EngineState::MAIN_MENU;
        }
    }
    return DefWindowProc(hWnd, message, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {

    WNDCLASSEX wc = { sizeof(WNDCLASSEX), CS_OWNDC, WndProc, 0L, 0L, hInstance, NULL, NULL, NULL, NULL, L"DX11Window", NULL };
    RegisterClassEx(&wc);
    HWND hWnd = CreateWindow(L"DX11Window", L"911 Lab - DirectX 11", WS_OVERLAPPEDWINDOW, 0, 0, settings.width, settings.height, NULL, NULL, hInstance, NULL);

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ShowWindow(hWnd, nCmdShow);


    engine->Init(hWnd, settings.width, settings.height);


    skyEngine.Initialize(engine->GetDevice());
    audio.InitAudio();
    audio.LoadMenuSounds();
    audio.LoadJukebox();
    VehicleTelemetry telemetryUI;
    RacingHUD racingHUD;
    bool g_ShowDebugUI = false;
    LapTimer g_LapTimer;

    engine->ConfigureUIScale(1920.0f, 1080.0f);
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;


    TextureManager* texMgr = new TextureManager(engine->GetDevice());
    Camera* camera = new Camera();
    Scene* mainScene = new Scene();
    PhysicsEngine* physics = new PhysicsEngine();
    Brakes *brakes = new Brakes();
    Suspension *suspension = new Suspension();
    Steering *steering = new Steering();
    Wheel *wheel = new Wheel();
    Tyres *tyres = new Tyres();
    MapLoader* m_mapTrack = nullptr;

    m_mapTrack = new MapLoader();
    VehicleRegistry vehicleRegistry;
    bool assetsLoaded = false;
    bool materialLoaded = false;
    CarLoader* playerModel = nullptr;
    GameObject* playerObject = nullptr;
    std::vector<GameObject*> aiObjects;

    ID3D11Buffer* cb = engine->GetConstantBuffer();
    camera->CycleCameraMode();
    engine->SetActiveCamera(camera);

    LARGE_INTEGER frequency, timeStart;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&timeStart);

    POINT centerPos = { 1920 / 2, 1080 / 2 };
    ClientToScreen(hWnd, &centerPos);


    MSG msg = {};
    while (msg.message != WM_QUIT)
    {
        if (PeekMessage(&msg, NULL, 0U, 0U, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        else
        {
            LARGE_INTEGER timeCur;
            QueryPerformanceCounter(&timeCur);
            float deltaTime = (float)(timeCur.QuadPart - timeStart.QuadPart) / (float)frequency.QuadPart;
            timeStart = timeCur;

            if (!io.WantCaptureMouse)
            {
                POINT currentMousePos;
                GetCursorPos(&currentMousePos);
                float dx = (float)(currentMousePos.x - centerPos.x);
                float dy = (float)(currentMousePos.y - centerPos.y);

                if (camera->IsInManualMode())
                {
                    if (dx != 0 || dy != 0)
                    {
                        camera->AdjustRotation(dx, dy);
                        SetCursorPos(centerPos.x, centerPos.y);
                    }
                }
                while (::ShowCursor(FALSE) >= 0)
                    ;
            }
            else
            {
                while (::ShowCursor(TRUE) < 0)
                    ;
            }

            Input::Update(camera);

            if (Input::IsTelemetryTogglePressed())
            {
                g_ShowDebugUI = !g_ShowDebugUI;
            }

            ImGuiIO &io = ImGui::GetIO();
            Input::GetControllerState();
            engine->SetBrakeAmount(Input::GetBrake());

            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();

            io.DisplayFramebufferScale = ImVec2(
                settings.width / io.DisplaySize.x,
                settings.height / io.DisplaySize.y);

            Input::FeedImGuiGamepadNavigation();
            ImGui::NewFrame();

            racingHUD.Draw(g_DebugTelemetry);

            if (menu.g_CurrentState == EngineState::MAIN_MENU)
            {
                if (assetsLoaded)
                {
                    mainScene->Clear();

                    camera->SetFollowTarget(nullptr);
                    delete m_mapTrack;
                    m_mapTrack = nullptr;
                    activeTrackEntry = nullptr;
                    assetsLoaded = false;
                    materialLoaded = false;
                }

                engine->BeginFrame(
                    hWnd,
                    camera->viewMatrix,
                    camera->projectionMatrix,
                    deltaTime,
                    camera);

                audio.StopJukebox();

                menu.m_StartSimulationTriggered = false;
                menu.Draw(*engine, audio, engine->GetUIContext());
                menu.HandleInput(audio);
            }

            else if (menu.g_CurrentState == EngineState::GAMEPLAY)
            {
                if (deltaTime > 0.033f)
                    deltaTime = 0.033f;

                g_LapTimer.DrawUI();

                audio.StopMenuMusic();
                audio.UpdateJukebox();

                if (!assetsLoaded)
                {

                    if (!m_mapTrack)
                    {
                        m_mapTrack = new MapLoader();
                    }

                    physics->SetSuspension(suspension);
                    LogiSteeringInitialize(true);

                    // ---------------------------------------------------------
                    // Resolve mode-specific race configuration
                    // ---------------------------------------------------------

                    TrackSelection trackSelection;
                    VehicleSelection playerSelection;
                    EnvironmentDefinition environment;
                    int totalLaps = 100;
                    EventDefinition event;

                    if (menu.m_GameMode == GameMode::Arcade)
                    {
                        trackSelection = menu.m_trackmenu.m_selectedTrack;
                        playerSelection = garage.m_PreviewSelection;
                        environment.startTime = 45.0f;
                        environment.dynamicTime = false;
                        totalLaps = 100;
                    }
                    else if (menu.m_GameMode == GameMode::GranTurismo)
                    {

                        if (!eventSession.IsActive())
                        {
                            eventSession = eventRegistry.CreateSession(menu.m_eventmenu.m_LaunchType, menu.m_eventmenu.m_SelectedEvent);
                        }

                        event = eventRegistry.Create(eventSession.GetCurrentEvent());
                        trackSelection = event.track;
                        playerSelection = raceGrid.GetPlayerSelection(event, garage.m_PreviewSelection);
                        environment = event.environment;
                        totalLaps = event.totalLaps;
                    }
                    else
                    {
                        // Gameplay should never be entered without
                        // selecting Arcade or Gran Turismo Mode.

                        OutputDebugStringA(
                            "ERROR: GAMEPLAY entered without a valid GameMode!\n");

                        menu.g_CurrentState = EngineState::MAIN_MENU;
                        continue;
                    }

                    // ---------------------------------------------------------
                    // Resolve track
                    // ---------------------------------------------------------

                    m_mapTrack->m_texMgr = texMgr;

                    std::string trackPath = "";

                    for (auto &track : g_TrackTable)
                    {
                        if (track.selection == trackSelection)
                        {
                            trackPath = track.path;
                            activeTrackEntry = &track;
                            break;
                        }
                    }

                    if (!activeTrackEntry)
                    {
                        OutputDebugStringA("ERROR: Selected track was not found in g_TrackTable!\n");
                        continue;
                    }
                     
                    GameConfig::activeTrack = trackSelection;
                    engine->ApplyEnvironmentDefinition(environment);
     

                    physics->SetWheel(wheel);
                    physics->SetBrakes(brakes);
                    physics->SetTyres(tyres);
                    

                    tyres->SetWheels(wheel->GetWheels());
                    tyres->SetSteering(steering);

                    
                    suspension->SetPhysicsPointers(physics->GetCarBody());
                    // ---------------------------------------------------------
                    // Create player vehicle definition
                    // ---------------------------------------------------------

                    VehicleDefinition car = vehicleRegistry.CreateDefinition(playerSelection);
                    physics->SetVehicleDefinition(car);
                    physics->Initialize();

                    // ---------------------------------------------------------
                    // Load track + collision
                    // ---------------------------------------------------------

                    if (m_mapTrack->OpenAndLoad(trackPath, engine->GetDevice(), engine->GetContext()))
                    {
                        physics->AddTriangleMeshCollider(m_mapTrack->GetVertices(), m_mapTrack->GetCollisionIndices());
                    }
                    const auto &markers = m_mapTrack->GetMarkers();

                    // ---------------------------------------------------------
                    // Track timing
                    // ---------------------------------------------------------

                    TrackTimingEntry timing = CreateTrackTiming(trackSelection, markers);
                    physics->SetTrackTiming(timing);

                    // ---------------------------------------------------------
                    // Grid / player spawn
                    // ---------------------------------------------------------

                    if (menu.m_GameMode == GameMode::GranTurismo)
                    {
                        // Build complete Event grid.
                        raceGrid.Build(event, markers, vehicleRegistry, *physics, engine->GetDevice(), engine->GetContext(), engine->GetTextureManager(), garage.m_PreviewSelection, engine->GetMaterialLoader());
                    }
                    else if (menu.m_GameMode == GameMode::Arcade)
                    {
                        // Arcade currently contains only the player. Spawn at grid position 0.
                        raceGrid.BuildPlayerSpawn(markers, *physics, 0);
                    }

                    physics->SetStartTransform(raceGrid.GetPlayerSpawn());
                    physics->CreatePhysicsWorld();

                    // ---------------------------------------------------------
                    // Load player vehicle assets
                    // ---------------------------------------------------------

                    vehicleRegistry.GetOrLoadVehicle(playerSelection, engine->GetDevice(), engine->GetContext(), engine->GetTextureManager(), engine->GetMaterialLoader());
                    VehicleAsset &vehicle = vehicleRegistry.GetVehicle(playerSelection);
                    playerModel = vehicle.model.get();
                    playerObject = vehicle.object.get();

                    // ---------------------------------------------------------
                    // Vehicle camera
                    // ---------------------------------------------------------

                    CameraDefinition cam = vehicleRegistry.CreateCameraDefinition(playerSelection);

                    // ---------------------------------------------------------
                    // Player upgrades / setup
                    // ---------------------------------------------------------

                    //if (menu.m_GameMode == GameMode::GranTurismo)
                    //{
                        ApplyEngineUpgrade(car, GetEngineUpgrade(upgrades.m_EngineUpgradeSelection));
                        ApplyWeightReductionUpgrade(car, GetWeightReductionUpgrade(upgrades.m_WeightReductionSelection));
                        ApplyTyresUpgrade(car, upgrades.m_TyreCompoundSelection);
                        ApplySetup(car, carsetup.m_CarSetupState);
                    //}

                    // ---------------------------------------------------------
                    // Apply player vehicle configuration
                    // ---------------------------------------------------------

                    audio.  SetVehicleAudioDefinition(car.audio);
                    camera->SetVehicleCameraDefinition(cam);
                    racingHUD.SetVehicleDefinition(car);
                    physics->SetConfiguredVehicleDefinition(car);
                    steering->SetVehicleDefinition(car);
                    suspension->SetVehicleDefinition(car);
                    brakes->SetVehicleDefinition(car);
                    suspension->SetWheels(wheel->GetWheels());
                    // ---------------------------------------------------------
                    // Scene / camera
                    // ---------------------------------------------------------

                    mainScene->SetChaseTarget(playerModel);
                    engine->SetScene(mainScene);
                    camera->SetFollowTarget(playerModel);

                    // ---------------------------------------------------------
                    // Race state
                    // ---------------------------------------------------------

                    g_LapTimer.Reset();
                    g_LapTimer.SetTotalLaps(totalLaps);
                    assetsLoaded = true;
                }

                telemetryUI.Draw(&g_ShowDebugUI, camera, playerModel, m_mapTrack);
                {
                    //ZoneScopedN("Physics");

                    physics->Update(deltaTime, Input::GetCurrentInputs());
                    g_LapTimer.Update(deltaTime);

                    if (physics->CheckAndResetPassedStartMeta())
                        g_LapTimer.TriggerStartMeta();
                    if (physics->CheckAndResetPassedSector1())
                        g_LapTimer.TriggerSector1();
                    if (physics->CheckAndResetPassedSector2())
                        g_LapTimer.TriggerSector2();
                }

                if (g_LapTimer.HasFinishedRace())
                {
                    if (eventSession.Advance())
                        assetsLoaded = false;
                    else
                        menu.g_CurrentState = EngineState::MAIN_MENU;
                }

                {
                   // ZoneScopedN("Transforms + Camera");

                    btTransform trans;
                    physics->GetCarTransform(trans);
                    XMMATRIX physicsWorld = physics->btTransformToXMMATRIX(trans);

                    if (playerModel && playerObject)
                    {
                        XMMATRIX finalWorld = XMMatrixTranslation(0.0f, -0.64f, 0.0f) * physicsWorld;
                        playerObject->SetWorldMatrix(finalWorld);
                        playerModel->SetModelPosition(trans.getOrigin().x(), trans.getOrigin().y(), trans.getOrigin().z());
                        playerModel->SetModelRotation(physicsWorld);
                    }

                    float groundHeight = 0.0f;

                    if (physics->GetGroundHeight(
                            camera->position.x,
                            camera->position.z,
                            groundHeight))
                    {
                        camera->SetGroundLevel(groundHeight + 1.7f);
                    }

                    camera->Update(deltaTime, *activeTrackEntry);
                }

                {
                 // ZoneScopedN("Shadow Pass");

               sceneData = engine->BuildSceneData(camera, playerObject, XMMatrixIdentity());
                    //TracyD3D11Zone(engine->GetTracyGpuContext(), "Shadow Pass GPU");

                    for (int cascade = 0; cascade < 2; cascade++)
                    {
                        engine->BeginShadowPass(cascade);
                        engine->PrepareShadowPass(sceneData, *activeTrackEntry, cascade, *camera);
                        m_mapTrack->DrawShadow(engine->GetContext(), cb, sceneData, engine->GetLightFrustum(cascade), engine->GetDepthStencilState(), engine->GetShadowAlphaPS());
                    }

                    sceneData = engine->BuildSceneData(camera, playerObject, XMMatrixIdentity()); 
                }

                {
                   // ZoneScopedN("Begin Frame");

                    engine->BeginFrame(hWnd, camera->viewMatrix, camera->projectionMatrix, deltaTime, camera);
                    sceneData = engine->BuildSceneData(camera, playerObject, XMMatrixIdentity());
                }

                devConsole.Draw();
                devConsole.ExecuteCommand(*engine, *physics);

                {
                 //   ZoneScopedN("Cars");

                    engine->RenderObject(playerObject, camera);
                    raceGrid.Render(*engine, *camera);
                }

                {
                  //  ZoneScopedN("Map");

                    if (m_mapTrack)
                    {
                        // TracyD3D11Zone(engine->GetTracyGpuContext(), "Map Zone GPU")
                             if (!materialLoaded)
                        {
                            std::string materialPath = activeTrackEntry->path;
                            materialPath.replace(materialPath.size() - 4, 4, ".mtl");
                            m_mapTrack->SetMaterialLibraryPath(materialPath);
                            loader.LoadMaterialLibrary(m_mapTrack->GetMaterialLibraryPath());
                            m_mapTrack->SetMaterialLoader(loader);
                            m_mapTrack->ResolveMaterials();
                            materialLoaded = true;
                        }

                        sceneData.view = XMMatrixTranspose(camera->viewMatrix);
                        sceneData.projection = XMMatrixTranspose(camera->projectionMatrix);
                        sceneData.world = XMMatrixTranspose(XMMatrixIdentity());

                        m_mapTrack->UpdateVisibleLights(engine->GetContext(), engine->GetLampStructuredBuffer(), engine->GetLampConstantBuffer(), camera->GetFrustum(), camera);
                        m_mapTrack->Draw(engine->GetContext(), cb, engine->GetLampConstantBuffer(), engine->GetLampResourceView(), sceneData, camera->GetFrustum(), engine->GetDepthStencilState(), camera->GetPosition(), activeTrackEntry->renderSettings);
                    }
                }

                {
                    //ZoneScopedN("Sky");
                   engine->GetSun().Render(engine->GetContext(), camera, skyEngine);
                   engine->GetClouds().Render(engine->GetContext(), skyEngine, *engine, camera);
                }
            }

            static bool showBulletDebug = false;
            static bool hWasPressed = false;

            const bool hDown = (GetAsyncKeyState('B') & 0x8000) != 0;

            if (hDown && !hWasPressed)
                showBulletDebug = !showBulletDebug;

            hWasPressed = hDown;

            if (showBulletDebug)
            {
               engine->RenderDebugLines(physics->GetDebugLines());
            }

            {
                //ZoneScopedN("UI");

                //engine->DrawShadowDebugView();
                ImGui::Render();
                ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            }

            {
                //ZoneScopedN("Audio");

                g_DebugTelemetry.avgSlipRatio = 0.0f;
                g_DebugTelemetry.avgSlipAngle = 0.0f;

                for (int i = 0; i < 4; i++)
                {
                    g_DebugTelemetry.avgSlipRatio = (std::max)(g_DebugTelemetry.avgSlipRatio,
                                                               std::fabs(g_DebugTelemetry.slipRatio[i]));

                    g_DebugTelemetry.avgSlipAngle = (std::max)(g_DebugTelemetry.avgSlipAngle,
                                                               std::fabs(g_DebugTelemetry.tyreSlipAngle[i]));
                }

                audio.Update(menu.g_CurrentState, g_DebugTelemetry.rpm, g_DebugTelemetry.throttle, g_DebugTelemetry.speed, g_DebugTelemetry.avgSlipRatio, g_DebugTelemetry.avgSlipAngle);
            }

            {
                //ZoneScopedN("EndFrame / Present");
                engine->EndFrame();

             int newWidth = 0;
                int newHeight = 0;

                bool resolutionRequested = false;

                // 1. Check the settings menu
                if (menu.ConsumeResolutionChange(newWidth, newHeight))
                {
                    resolutionRequested = true;
                }

                // 2. Check the developer console
                if (devConsole.ConsumeResolutionRequest(newWidth, newHeight))
                {
                    resolutionRequested = true;
                }

                // 3. Execute the SAME resize pipeline
                if (resolutionRequested)
                {
                    if (engine->Resize(newWidth, newHeight))
                    {
                        settings.width = static_cast<float>(newWidth);
                        settings.height = static_cast<float>(newHeight);             

                        RECT rect = {0, 0, newWidth, newHeight};

                        DWORD style = static_cast<DWORD>(
                            GetWindowLongPtr(hWnd, GWL_STYLE));

                        DWORD exStyle = static_cast<DWORD>(
                            GetWindowLongPtr(hWnd, GWL_EXSTYLE));

                    }
                }

                engine->CollectTracyGpu();
                FrameMark;
            }
        }
    }

    audio.ShutdownAudio();
    LogiSteeringShutdown();
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    if (m_mapTrack) delete m_mapTrack;
    delete physics; delete engine; delete camera; delete texMgr;
    delete suspension; delete brakes; delete steering;
    delete tyres; delete wheel;

    CoUninitialize();
    return (int)msg.wParam;
}
