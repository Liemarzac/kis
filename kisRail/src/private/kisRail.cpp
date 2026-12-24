#include <kisRail/rail.h>
#include <kisRail/kisSignal.h>

#include <kisCore/kisCore.h>
#include <kisCore/kisMem.h>
#include <kisEngine/kisGame.h>
#include <kisEngine/kisWorld.h>

//--------------------------------------------------------------------------
// The railway game's state. For now one signal, stepping through its aspects.
//--------------------------------------------------------------------------
struct kisRail
{
    kisSignal m_signal;
    bool m_bSignalCreated;
    double m_time;          // Seconds since the game started.
};

const double k_kisRailAspectDuration = 2.0;    // Seconds each aspect is shown.

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static kisRail* g_kisRail = nullptr;

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static void kisRailInit(kisWorld& world)
{
    g_kisRail = KIS_NEW(kisMemTag::App, "rail") kisRail();

    // The signal at the origin, lamps facing +Y, and the camera on the line in front of it, about at a
    // train driver's eye level.
    g_kisRail->m_bSignalCreated = kisSignalCreate(world, kisTransform(), g_kisRail->m_signal);

    kisCamera& camera = kisWorldGetCamera(world);
    camera.m_position = kisVec3(1.8f, 8.0f, 2.8f);
    camera.m_target = kisVec3(0.0f, 0.0f, 2.6f);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static void kisRailUpdate(kisWorld& world, float dt)
{
    g_kisRail->m_time += dt;

    if(g_kisRail->m_bSignalCreated)
    {
        const uint64_t step = (uint64_t)(g_kisRail->m_time / k_kisRailAspectDuration);
        const kisSignalAspect aspect = (kisSignalAspect)(step % (uint64_t)kisSignalAspect::Count);
        if(aspect != g_kisRail->m_signal.m_aspect)
        {
            kisSignalSetAspect(world, g_kisRail->m_signal, aspect);
        }
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static void kisRailShutdown(kisWorld& world)
{
    if(g_kisRail->m_bSignalCreated)
    {
        kisSignalDestroy(world, g_kisRail->m_signal);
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
