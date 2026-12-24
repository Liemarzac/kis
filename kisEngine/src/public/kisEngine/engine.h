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

#if __cplusplus
}
#endif
