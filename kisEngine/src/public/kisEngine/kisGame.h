#pragma once

struct kisWorld;

//--------------------------------------------------------------------------
// A game: what kisEngine calls to run it. The engine owns the world and the frame loop; the game
// fills the world in m_init, changes it every frame in m_update and frees what it made in
// m_shutdown. dt is the time since the previous update, in seconds. A game library exports one of
// these through its C API, and the app passes it to kisEngineInit.
//--------------------------------------------------------------------------
struct kisGameInterface
{
    void (*m_init)(kisWorld& world);
    void (*m_update)(kisWorld& world, float dt);
    void (*m_shutdown)(kisWorld& world);
};
