#pragma once

#if __cplusplus
extern "C" {
#endif

struct kisGameInterface;

//--------------------------------------------------------------------------
// The railway game, for kisEngineInitParams::m_game.
//--------------------------------------------------------------------------
const struct kisGameInterface* kisRailGetGame(void);

#if __cplusplus
}
#endif
