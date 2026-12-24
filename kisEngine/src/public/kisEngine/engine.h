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
// Keys held down: a key going down (down 1) or up (0), and every key up when the app loses the keyboard.
// Arrow keys are 0xF700 up, 0xF701 down, 0xF702 left, 0xF703 right.
//--------------------------------------------------------------------------
void kisEngineKeyState(unsigned int character, int down);
void kisEngineReleaseKeys(void);

//--------------------------------------------------------------------------
// Gestures moving the view: its content dragged by (dx, dy) view heights (x right, y down), scaled up by
// a factor (above 1 zooms in), turned by an angle in radians (anticlockwise).
//--------------------------------------------------------------------------
void kisEnginePan(float dx, float dy);
void kisEngineZoom(float factor);
void kisEngineRotate(float angle);

//--------------------------------------------------------------------------
// Pixels per point of the view's screen (2 on Retina screens), for sizing the user interface.
//--------------------------------------------------------------------------
void kisEngineSetContentScale(float contentScale);

#if __cplusplus
}
#endif
