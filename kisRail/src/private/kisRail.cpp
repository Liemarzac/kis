#include <kisRail/rail.h>
#include <kisRail/kisRailDemo.h>
#include <kisRail/kisSignalBox.h>
#include <kisRail/kisStation.h>
#include <kisRail/kisTrackBuilder.h>
#include <kisRail/kisTrackLayout.h>
#include <kisRail/kisTrainFleet.h>

#include <kisCore/kisCore.h>
#include <kisCore/kisMem.h>
#include <kisEngine/kisCameraOrbit.h>
#include <kisEngine/kisGame.h>
#include <kisEngine/kisToolbar.h>
#include <kisEngine/kisWorld.h>

//--------------------------------------------------------------------------
// The railway game's state: track, starting as a loop with a station (kisRailDemoLayout), that the
// player builds on, trains on it (one running round the loop), and signals keeping them apart.
//--------------------------------------------------------------------------
struct kisRail
{
    kisEntityHandle m_ground = k_kisInvalidEntity;
    kisTrackLayout m_track;
    kisTrackBuilder m_builder;
    kisTrainFleet m_trains;
    kisSignalBox m_signals;
    kisCameraOrbit m_cameraOrbit;       // The player moves the camera round the layout.
    kisToolbar m_toolbar;
    kisToolbar m_switches;              // Above the toolbar while the Switch tool is selected.
    kisToolbar m_stationSizes;          // Above the toolbar while the Station tool is selected.
    kisToolbar m_trainSizes;            // Above the toolbar while the Train tool is selected.
    bool m_bToolbarCreated;
    bool m_bSwitchesCreated;
    bool m_bTrainSizesCreated;
    bool m_bStationSizesCreated;
};

const float k_kisRailGroundHalfSize = 300.0f;   // From the origin to the ground's edges (31 cells of 20 m), near enough.

//--------------------------------------------------------------------------
// The tools, in the toolbar's order. Keys 1 to 7 select them too, and Escape goes
// back to Select, the first and the one selected at the start.
//--------------------------------------------------------------------------
enum class kisRailTool : uint32_t
{
    Select,
    Track,
    Switch,
    Station,
    Train,
    Signal,
    Remove,
    Count
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static const char* const s_kisRailToolIcons[(uint32_t)kisRailTool::Count] = {
    "ui/tool_select.ktex",
    "ui/tool_track.ktex",
    "ui/tool_switch.ktex",
    "ui/tool_station.ktex",
    "ui/tool_train.ktex",
    "ui/tool_signal.ktex",
    "ui/tool_remove.ktex",
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static const bool s_kisRailToolAvailable[(uint32_t)kisRailTool::Count] = {true, true, true, true, true, true, true};

//--------------------------------------------------------------------------
// The switches, left and right, in the row above the toolbar.
//--------------------------------------------------------------------------
static const char* const s_kisRailSwitchIcons[2] = {
    "ui/switch_left.ktex",
    "ui/switch_right.ktex",
};

//--------------------------------------------------------------------------
// The station sizes, 1 to 4 platform tracks, in the row above the toolbar.
//--------------------------------------------------------------------------
static const char* const s_kisRailStationIcons[k_kisStationMaxPlatformTracks] = {
    "ui/station_1.ktex",
    "ui/station_2.ktex",
    "ui/station_3.ktex",
    "ui/station_4.ktex",
};

//--------------------------------------------------------------------------
// The trains' lengths, 1 to 4 carriages, in the row above the toolbar.
//--------------------------------------------------------------------------
static const char* const s_kisRailTrainIcons[k_kisTrainMaxCarriages] = {
    "ui/train_1.ktex",
    "ui/train_2.ktex",
    "ui/train_3.ktex",
    "ui/train_4.ktex",
};

const uint32_t k_kisRailDemoTrainCarriages = 3;

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static kisRail* g_kisRail = nullptr;

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static void kisRailInit(kisWorld& world)
{
    g_kisRail = KIS_NEW(kisMemTag::App, "rail") kisRail();

    g_kisRail->m_ground = kisWorldAddModel(world, "track/ground.kmesh", kisTransform());

    kisTrackPiece pieces[k_kisRailDemoMaxPieces];
    const uint32_t nPieces = kisRailDemoLayout(pieces);
    for(uint32_t i = 0; i < nPieces; ++i)
    {
        kisTrackLayoutAdd(world, g_kisRail->m_track, pieces[i]);
    }

    // Signals round the loop and at the ends of the station's tracks.
    kisTrackPosition signals[k_kisRailDemoMaxSignals];
    const uint32_t nSignals = kisRailDemoSignals(pieces, signals);
    for(uint32_t i = 0; i < nSignals; ++i)
    {
        kisSignalBoxAdd(world, g_kisRail->m_signals, g_kisRail->m_track.m_network, signals[i]);
    }

    // A train on the loop's second side, setting off south: a click on it with the Select tool stops it.
    kisTrain train;
    if(kisTrainPlace(g_kisRail->m_track.m_network, kisTrackPosition{k_kisRailDemoSecondSide + 5, 0, 10.0f, 1}, k_kisRailDemoTrainCarriages, train))
    {
        train.m_bRunning = true;
        kisTrainFleetAdd(world, g_kisRail->m_trains, g_kisRail->m_track.m_network, train);
    }

    g_kisRail->m_bToolbarCreated = kisToolbarCreate(s_kisRailToolIcons, (uint32_t)kisRailTool::Count, g_kisRail->m_toolbar);
    if(g_kisRail->m_bToolbarCreated)
    {
        for(uint32_t i = 0; i < (uint32_t)kisRailTool::Count; ++i)
        {
            kisToolbarSetEnabled(g_kisRail->m_toolbar, i, s_kisRailToolAvailable[i]);
        }
    }
    g_kisRail->m_bSwitchesCreated = kisToolbarCreate(s_kisRailSwitchIcons, 2, g_kisRail->m_switches);
    g_kisRail->m_switches.m_row = 1;
    kisToolbarSetVisible(g_kisRail->m_switches, false);
    g_kisRail->m_bTrainSizesCreated = kisToolbarCreate(s_kisRailTrainIcons, k_kisTrainMaxCarriages, g_kisRail->m_trainSizes);
    g_kisRail->m_trainSizes.m_row = 1;
    kisToolbarSetVisible(g_kisRail->m_trainSizes, false);
    g_kisRail->m_bStationSizesCreated = kisToolbarCreate(s_kisRailStationIcons, k_kisStationMaxPlatformTracks, g_kisRail->m_stationSizes);
    g_kisRail->m_stationSizes.m_row = 1;
    kisToolbarSetVisible(g_kisRail->m_stationSizes, false);

    // The camera above the south of the layout, looking down over it, as a builder would; the player
    // moves it from there, over the ground.
    kisCamera& camera = kisWorldGetCamera(world);
    camera.m_position = kisVec3(40.0f, -150.0f, 190.0f);
    camera.m_target = kisVec3(15.0f, 70.0f, 0.0f);
    kisCameraOrbitFromCamera(camera, g_kisRail->m_cameraOrbit);
    g_kisRail->m_cameraOrbit.m_boundsMin = kisVec2(-k_kisRailGroundHalfSize);
    g_kisRail->m_cameraOrbit.m_boundsMax = kisVec2(k_kisRailGroundHalfSize);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static void kisRailUpdate(kisWorld& world, float dt)
{
    // The camera first, so the pointer picks the ground where it now is.
    kisCamera& camera = kisWorldGetCamera(world);
    kisCameraOrbitUpdate(g_kisRail->m_cameraOrbit, kisWorldGetInput(world), dt, camera.m_fovY);
    kisCameraOrbitApply(g_kisRail->m_cameraOrbit, camera);

    // The toolbar first: it takes the pointer when it is over it.
    kisRailTool tool = kisRailTool::Select;
    if(g_kisRail->m_bToolbarCreated)
    {
        const kisInput& input = kisWorldGetInput(world);
        for(uint32_t i = 0; i < (uint32_t)kisRailTool::Count; ++i)
        {
            if(kisInputKeyPressed(input, '1' + i))
            {
                kisToolbarSelect(g_kisRail->m_toolbar, i);
            }
        }
        if(kisInputKeyPressed(input, k_kisKeyEscape))
        {
            kisToolbarSelect(g_kisRail->m_toolbar, (uint32_t)kisRailTool::Select);
        }
        kisToolbarUpdate(world, g_kisRail->m_toolbar);
        tool = (kisRailTool)g_kisRail->m_toolbar.m_selected;
    }

    // The switches show while the Switch tool is selected, the station sizes while the Station tool is.
    kisTrackBuilderChoice choice;
    if(g_kisRail->m_bSwitchesCreated)
    {
        kisToolbarSetVisible(g_kisRail->m_switches, tool == kisRailTool::Switch);
        kisToolbarUpdate(world, g_kisRail->m_switches);
        choice.m_switch = g_kisRail->m_switches.m_selected == 0 ? kisTrackPieceType::SwitchLeft : kisTrackPieceType::SwitchRight;
    }
    uint32_t nCarriages = 1;
    if(g_kisRail->m_bTrainSizesCreated)
    {
        kisToolbarSetVisible(g_kisRail->m_trainSizes, tool == kisRailTool::Train);
        kisToolbarUpdate(world, g_kisRail->m_trainSizes);
        nCarriages = g_kisRail->m_trainSizes.m_selected + 1;
    }
    if(g_kisRail->m_bStationSizesCreated)
    {
        kisToolbarSetVisible(g_kisRail->m_stationSizes, tool == kisRailTool::Station);
        kisToolbarUpdate(world, g_kisRail->m_stationSizes);
        choice.m_nStationTracks = g_kisRail->m_stationSizes.m_selected + 1;
    }

    // The trains and the signals before the track builder: a click on a train or a signal is theirs.
    const kisTrainFleetMode fleetMode = tool == kisRailTool::Select ? kisTrainFleetMode::Select
                                      : tool == kisRailTool::Train ? kisTrainFleetMode::Train
                                      : tool == kisRailTool::Remove ? kisTrainFleetMode::Remove
                                      : kisTrainFleetMode::Other;
    kisTrainFleetUpdate(world, g_kisRail->m_trains, g_kisRail->m_track, fleetMode, nCarriages, g_kisRail->m_signals.m_positions, k_kisSignalMax, dt);
    const kisSignalBoxMode signalMode = tool == kisRailTool::Signal ? kisSignalBoxMode::Signal
                                      : tool == kisRailTool::Remove ? kisSignalBoxMode::Remove
                                      : kisSignalBoxMode::Other;
    kisSignalBoxUpdate(world, g_kisRail->m_signals, g_kisRail->m_track, signalMode, g_kisRail->m_trains.m_trains, k_kisTrainFleetMaxTrains);

    const kisTrackBuilderMode builderMode = tool == kisRailTool::Track ? kisTrackBuilderMode::Lay
                                          : tool == kisRailTool::Switch ? kisTrackBuilderMode::Switch
                                          : tool == kisRailTool::Station ? kisTrackBuilderMode::Station
                                          : tool == kisRailTool::Remove ? kisTrackBuilderMode::Remove
                                          : kisTrackBuilderMode::Off;
    kisTrackBuilderUpdate(world, g_kisRail->m_builder, g_kisRail->m_track, builderMode, choice);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static void kisRailShutdown(kisWorld& world)
{
    kisSignalBoxDestroy(world, g_kisRail->m_signals);

    if(g_kisRail->m_bToolbarCreated)
    {
        kisToolbarDestroy(g_kisRail->m_toolbar);
    }
    if(g_kisRail->m_bSwitchesCreated)
    {
        kisToolbarDestroy(g_kisRail->m_switches);
    }
    if(g_kisRail->m_bTrainSizesCreated)
    {
        kisToolbarDestroy(g_kisRail->m_trainSizes);
    }
    if(g_kisRail->m_bStationSizesCreated)
    {
        kisToolbarDestroy(g_kisRail->m_stationSizes);
    }
    kisTrainFleetDestroy(world, g_kisRail->m_trains);
    kisTrackBuilderDestroy(world, g_kisRail->m_builder, g_kisRail->m_track);
    kisTrackLayoutClear(world, g_kisRail->m_track);
    if(g_kisRail->m_ground.m_index != k_kisInvalidEntity.m_index)
    {
        kisWorldRemoveEntity(world, g_kisRail->m_ground);
    }

    KIS_DELETE(g_kisRail);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static const kisGameInterface s_kisRailGame = {
    .m_init = kisRailInit,
    .m_update = kisRailUpdate,
    .m_shutdown = kisRailShutdown,
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
const kisGameInterface* kisRailGetGame(void)
{
    return &s_kisRailGame;
}
