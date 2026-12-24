#pragma once

#if __cplusplus
extern "C" {
#endif

struct kisGameInterface;

typedef struct kisEngineInitParams
{
    const void* m_metalLayer;
    char m_dataPath[256];
    const struct kisGameInterface* m_game;     // The game to run, from the game library (kisRailGetGame).
} kisEngineInitParams;

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineInit(const kisEngineInitParams* params);
void kisEngineShutdown();

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineRender();
void kisEngineResize(unsigned int width, unsigned int height);

//--------------------------------------------------------------------------
// The player's input, as the app gets it. The pointer's position is in the view, from (0, 0) at its top
// left to (1, 1) at its bottom right. Buttons: 0 primary (left mouse button, tap), 1 secondary (right
// mouse button, long press). A key is the character it types. Events before kisEngineInit are dropped.
//--------------------------------------------------------------------------
void kisEnginePointerMove(float x, float y);
void kisEnginePointerExit(void);
void kisEnginePointerButton(unsigned int button, int down);
void kisEngineKey(unsigned int character);

//--------------------------------------------------------------------------
// Pixels per point of the view's screen (2 on Retina screens), for sizing the user interface.
//--------------------------------------------------------------------------
void kisEngineSetContentScale(float contentScale);

#if __cplusplus
}
#endif
