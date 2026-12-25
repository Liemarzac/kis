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
    kisToolbar m_turnViewLeft;          // At the view's top corners: they turn the camera.
    kisToolbar m_turnViewRight;
    kisToolbar m_turnPiece;             // Between them while a tool that places something turnable is selected.
    kisVec2 m_aim = kisVec2(0.5f, 0.45f);   // Where in the view the pointer last was on the layout.
    bool m_bToolbarCreated;
    bool m_bSwitchesCreated;
    bool m_bTrainSizesCreated;
    bool m_bStationSizesCreated;
    bool m_bTurnViewLeftCreated;
    bool m_bTurnViewRightCreated;
    bool m_bTurnPieceCreated;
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
const float k_kisRailTurnViewAngle = 0.25f * (float)k_kisPI;    // Per press of a camera button.

//--------------------------------------------------------------------------
// A single button at the top of the view that acts when pressed.
//--------------------------------------------------------------------------
static bool kisRailCreateButton(const char* icon, kisToolbarAlign align, kisToolbar& toolbar_out)
{
    const bool bCreated = kisToolbarCreate(&icon, 1, toolbar_out);
    toolbar_out.m_bTop = true;
    toolbar_out.m_align = align;
    toolbar_out.m_bMomentary = true;
    return bCreated;
}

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
    g_kisRail->m_bTurnViewLeftCreated = kisRailCreateButton("ui/turn_view_left.ktex", kisToolbarAlign::Left, g_kisRail->m_turnViewLeft);
    g_kisRail->m_bTurnViewRightCreated = kisRailCreateButton("ui/turn_view_right.ktex", kisToolbarAlign::Right, g_kisRail->m_turnViewRight);
    g_kisRail->m_bTurnPieceCreated = kisRailCreateButton("ui/turn_piece.ktex", kisToolbarAlign::Centre, g_kisRail->m_turnPiece);
    kisToolbarSetVisible(g_kisRail->m_turnPiece, false);

    // The camera above the south of the layout, looking down over it, as a builder would; the player
    // moves it from there, over the ground.
    kisCamera& camera = kisWorldGetCamera(world);
    camera.m_position = kisVec3(57.0f, -220.0f, 265.0f);
    camera.m_target = kisVec3(28.0f, 55.0f, 0.0f);
    kisCameraOrbitFromCamera(camera, g_kisRail->m_cameraOrbit);
    g_kisRail->m_cameraOrbit.m_boundsMin = kisVec2(-k_kisRailGroundHalfSize);
    g_kisRail->m_cameraOrbit.m_boundsMax = kisVec2(k_kisRailGroundHalfSize);
}

//--------------------------------------------------------------------------
// Whether a point of the view is over the toolbar or a camera button, all there is with the Select tool.
//--------------------------------------------------------------------------
static bool kisRailSelectInterfaceContains(const kisWorld& world, kisVec2 point)
{
    return kisToolbarContains(world, g_kisRail->m_toolbar, point)
        || (g_kisRail->m_bTurnViewLeftCreated && kisToolbarContains(world, g_kisRail->m_turnViewLeft, point))
        || (g_kisRail->m_bTurnViewRightCreated && kisToolbarContains(world, g_kisRail->m_turnViewRight, point));
}

//--------------------------------------------------------------------------
// The buttons that turn the camera and what is being placed. While the pointer is over the latter, the
// rest of the frame has it back where it was last on the layout, so the preview floats there and shows
// the turn; a press is the 'r' key.
//--------------------------------------------------------------------------
static void kisRailUpdateTurnButtons(kisWorld& world, kisRailTool tool)
{
    if(g_kisRail->m_bTurnViewLeftCreated && kisToolbarUpdate(world, g_kisRail->m_turnViewLeft) != k_kisToolbarNoButton)
    {
        kisCameraOrbitTurn(g_kisRail->m_cameraOrbit, k_kisRailTurnViewAngle);
    }
    if(g_kisRail->m_bTurnViewRightCreated && kisToolbarUpdate(world, g_kisRail->m_turnViewRight) != k_kisToolbarNoButton)
    {
        kisCameraOrbitTurn(g_kisRail->m_cameraOrbit, -k_kisRailTurnViewAngle);
    }

    kisInput& input = kisWorldGetInput(world);
    if(g_kisRail->m_bTurnPieceCreated)
    {
        const bool bTurnable = tool == kisRailTool::Track || tool == kisRailTool::Switch || tool == kisRailTool::Station || tool == kisRailTool::Train || tool == kisRailTool::Signal;
        kisToolbarSetVisible(g_kisRail->m_turnPiece, bTurnable);
        const bool bPressed = kisToolbarUpdate(world, g_kisRail->m_turnPiece) != k_kisToolbarNoButton;
        if(input.m_bPointerInView && kisToolbarContains(world, g_kisRail->m_turnPiece, input.m_pointer))
        {
            input.m_pointer = g_kisRail->m_aim;
            input.m_bPointerCaptured = false;
            input.m_bButtonPressed[(uint32_t)kisPointerButton::Primary] = false;
            input.m_bButtonPressed[(uint32_t)kisPointerButton::Secondary] = false;
            if(bPressed)
            {
                kisInputKey(input, 'r');
            }
        }
    }
    if(kisInputPointerForGame(input))
    {
        g_kisRail->m_aim = input.m_pointer;
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static void kisRailUpdate(kisWorld& world, float dt)
{
    // With the Select tool a finger dragged over the layout pans, unless it landed on a button. The
    // other tools leave a drag to the pointer: their preview follows the finger, or the Track tool draws
    // track with it.
    kisInput& dragInput = kisWorldGetInput(world);
    if(g_kisRail->m_bToolbarCreated && g_kisRail->m_toolbar.m_selected == (uint32_t)kisRailTool::Select
       && !kisRailSelectInterfaceContains(world, dragInput.m_dragStart))
    {
        kisInputDragPans(dragInput);
    }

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

    const kisVec2 pointer = kisWorldGetInput(world).m_pointer;
    kisRailUpdateTurnButtons(world, tool);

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
    const kisVec2 dragStart = kisWorldGetInput(world).m_dragStart;
    choice.m_bDragFromInterface = kisRailSelectInterfaceContains(world, dragStart)
                               || (g_kisRail->m_bTurnPieceCreated && kisToolbarContains(world, g_kisRail->m_turnPiece, dragStart));
    kisTrackBuilderUpdate(world, g_kisRail->m_builder, g_kisRail->m_track, builderMode, choice);
    if(g_kisRail->m_builder.m_placedJunction.m_slot != k_kisTrackInvalidPiece)
    {
        kisTrainFleetFollowJunction(g_kisRail->m_trains, g_kisRail->m_builder.m_placedJunction);
        kisSignalBoxFollowJunction(g_kisRail->m_signals, g_kisRail->m_builder.m_placedJunction);
    }

    kisWorldGetInput(world).m_pointer = pointer;    // Where it really is, for the next frame.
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
    if(g_kisRail->m_bTurnViewLeftCreated)
    {
        kisToolbarDestroy(g_kisRail->m_turnViewLeft);
    }
    if(g_kisRail->m_bTurnViewRightCreated)
    {
        kisToolbarDestroy(g_kisRail->m_turnViewRight);
    }
    if(g_kisRail->m_bTurnPieceCreated)
    {
        kisToolbarDestroy(g_kisRail->m_turnPiece);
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
