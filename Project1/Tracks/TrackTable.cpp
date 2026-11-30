#include "TrackTable.h"


TrackSelection GameConfig::activeTrack = TrackSelection::TestCourse;


    std::vector<TrackEntry> g_TrackTable =
    {
        { TrackSelection::AutumnRing,      "Tracks/AutumnRing/AutumnRing.fbx",              TrackRenderSettings     { 0.25f, 1000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::ElCapitan,       "Tracks/ElCapitan/ElCapitan.fbx",                TrackRenderSettings     { 0.25f, 5000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::Spa,             "Tracks/SpaFrancorshamps/SPA4.fbx",              TrackRenderSettings     { 0.25f, 5000.0f, 50.0f,  200.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::GrandValley,     "Tracks/GrandValleySpeedway/GrandValley.fbx",    TrackRenderSettings     { 0.25f, 1000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::TrialMountain,   "Tracks/TrialMountain/TrialMountain.fbx",        TrackRenderSettings     { 0.25f, 1000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.f } },
        { TrackSelection::HighSpeedRing,   "Tracks/HighSpeedRing/HighSpeedRing.fbx",        TrackRenderSettings     { 0.25f, 1000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::MidfieldRaceway, "Tracks/MidfieldRaceway/MidfieldRaceway.fbx",    TrackRenderSettings     { 0.25f, 1000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::TestCourse,      "Tracks/TestCourse/TestCourse5.fbx",             TrackRenderSettings     { 0.25f, 5000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::RouteX,          "Tracks/RouteX/RouteX.fbx",                      TrackRenderSettings     { 0.25f, 8000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::Nordschleife,    "Tracks/Nurburgring/Nordschleife2.fbx",          TrackRenderSettings     { 0.25f, 5000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::BeginnerCourse,  "Tracks/BeginnerCourse/BeginnerCourse.fbx",      TrackRenderSettings     { 0.25f, 1000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::Motorland,       "Tracks/Motorland/Motorland.fbx",                TrackRenderSettings     { 0.25f, 1000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::Tsukuba,         "Tracks/Tsukuba/Tsukuba.fbx",                    TrackRenderSettings     { 0.25f, 1000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::LeMans,          "Tracks/LeMans/LeMans.fbx",                      TrackRenderSettings     { 0.25f, 1000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::DeepForest,      "Tracks/DeepForestRaceway/DeepForestRaceway.fbx",TrackRenderSettings     { 0.25f, 1000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::SSR5, "Tracks/SpecialStageRoute5/SSR5.fbx",                       TrackRenderSettings     { 0.25f, 5000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::SanAndreas, "Tracks/Trees/Trees.fbx",                             TrackRenderSettings     { 0.25f, 2500.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::Suzuka,            "Tracks/Suzuka/Suzuka.fbx",                    TrackRenderSettings     { 0.25f, 5000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::Bayview, "Tracks/Bayview/Bayview.fbx",                            TrackRenderSettings     { 0.25f, 5000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::Bathurst, "Tracks/Bathurst/Bathurst.fbx",                         TrackRenderSettings     { 0.25f, 5000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::Eiger, "Tracks/EigerNordwand/EigerNordwand.fbx",                  TrackRenderSettings     { 0.25f, 5000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 2000.0f, 2000.0f, 2000.0f } },
        { TrackSelection::CostaDiAmalfi, "Tracks/CostaDiAmalfi/CostaDiAmalfi2.fbx",         TrackRenderSettings     { 0.25f, 1000.0f, 350.0f, 800.0f, 1500.0f, 50.0f, 5000.0f, 2000.0f, 2000.0f } },
    };