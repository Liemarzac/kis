#pragma once

#include <kisCore/kisCore.h>
#include <kisCore/kisMath.h>

//--------------------------------------------------------------------------
// Pointer buttons: a mouse's left and right buttons, or on a touch screen a tap and a long press.
//--------------------------------------------------------------------------
enum class kisPointerButton : uint8_t
{
    Primary,
    Secondary,
    Count
};

const uint32_t k_kisInputMaxKeysPerFrame = 16;
const uint32_t k_kisInputMaxKeysDown = 8;

const uint32_t k_kisKeyEscape = 0x1B;

// Keys that type no character, as macOS reports them (its function-key range).
const uint32_t k_kisKeyUp = 0xF700;
const uint32_t k_kisKeyDown = 0xF701;
const uint32_t k_kisKeyLeft = 0xF702;
const uint32_t k_kisKeyRight = 0xF703;

//--------------------------------------------------------------------------
// What the player did since the previous frame, from the app's pointer, key and gesture events. The
// pointer's position is in the view, from (0, 0) at its top left to (1, 1) at its bottom right. The
// gestures move the view: m_pan is how far its content was dragged, in view heights (positive x right,
// positive y down); m_zoom is how much it was scaled up (1 for no change); m_rotate is how far it was
// turned, in radians anticlockwise.
// A drag is one finger moving over a touch screen: m_drag is how far, as m_pan. What it does is the
// game's choice: nothing more than moving the pointer, or panning (kisInputDragPans).
//--------------------------------------------------------------------------
struct kisInput
{
    kisVec2 m_pointer = kisVec2(0.0f);
    bool m_bPointerInView = false;
    bool m_bPointerCaptured = false;    // Over the user interface this frame: the game leaves it alone.
    bool m_bButtonDown[(uint32_t)kisPointerButton::Count] = {};
    bool m_bButtonPressed[(uint32_t)kisPointerButton::Count] = {};     // Went down this frame.
    bool m_bButtonReleased[(uint32_t)kisPointerButton::Count] = {};    // Went up this frame.
    uint32_t m_keysPressed[k_kisInputMaxKeysPerFrame] = {};            // Characters typed this frame, lower case.
    uint32_t m_nKeysPressed = 0;
    uint32_t m_keysDown[k_kisInputMaxKeysDown] = {};                   // Held down, lower case.
    uint32_t m_nKeysDown = 0;
    kisVec2 m_pan = kisVec2(0.0f);
    float m_zoom = 1.0f;
    float m_rotate = 0.0f;
    bool m_bDragging = false;           // A drag was going on during this frame.
    bool m_bDragEnded = false;          // It ended during this frame,
    bool m_bDragCancelled = false;      // not by the finger lifting: what it was doing should be dropped.
    kisVec2 m_dragStart = kisVec2(0.0f);    // Where its finger landed, in the view as m_pointer.
    kisVec2 m_drag = kisVec2(0.0f);
};

//--------------------------------------------------------------------------
// Whether the game has the pointer: in the view, and not over the user interface.
//--------------------------------------------------------------------------
inline bool kisInputPointerForGame(const kisInput& input)
{
    return input.m_bPointerInView && !input.m_bPointerCaptured;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
inline bool kisInputButtonPressed(const kisInput& input, kisPointerButton button)
{
    return input.m_bButtonPressed[(uint32_t)button];
}

//--------------------------------------------------------------------------
// Whether the character, in lower case, was typed this frame.
//--------------------------------------------------------------------------
inline bool kisInputKeyPressed(const kisInput& input, uint32_t character)
{
    for(uint32_t i = 0; i < input.m_nKeysPressed; ++i)
    {
        if(input.m_keysPressed[i] == character)
        {
            return true;
        }
    }
    return false;
}

//--------------------------------------------------------------------------
// Whether the key, in lower case, is held down.
//--------------------------------------------------------------------------
inline bool kisInputKeyDown(const kisInput& input, uint32_t character)
{
    for(uint32_t i = 0; i < input.m_nKeysDown; ++i)
    {
        if(input.m_keysDown[i] == character)
        {
            return true;
        }
    }
    return false;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
inline uint32_t kisInputLowerCase(uint32_t character)
{
    return character >= 'A' && character <= 'Z' ? character + ('a' - 'A') : character;
}

//--------------------------------------------------------------------------
// The app's events, as they come.
//--------------------------------------------------------------------------
inline void kisInputPointerMove(kisInput& input, float x, float y)
{
    input.m_pointer = kisVec2(x, y);
    input.m_bPointerInView = true;
}

inline void kisInputPointerExit(kisInput& input)
{
    input.m_bPointerInView = false;
}

inline void kisInputPointerButton(kisInput& input, kisPointerButton button, bool bDown)
{
    const uint32_t i = (uint32_t)button;
    if(bDown && !input.m_bButtonDown[i])
    {
        input.m_bButtonPressed[i] = true;
    }
    if(!bDown && input.m_bButtonDown[i])
    {
        input.m_bButtonReleased[i] = true;
    }
    input.m_bButtonDown[i] = bDown;
}

inline void kisInputKey(kisInput& input, uint32_t character)
{
    character = kisInputLowerCase(character);
    if(input.m_nKeysPressed < k_kisInputMaxKeysPerFrame)
    {
        input.m_keysPressed[input.m_nKeysPressed++] = character;
    }
}

// A key going down or up; going down does not type it (kisInputKey does).
inline void kisInputKeyState(kisInput& input, uint32_t character, bool bDown)
{
    character = kisInputLowerCase(character);
    for(uint32_t i = 0; i < input.m_nKeysDown; ++i)
    {
        if(input.m_keysDown[i] == character)
        {
            if(!bDown)
            {
                input.m_keysDown[i] = input.m_keysDown[--input.m_nKeysDown];
            }
            return;
        }
    }
    if(bDown && input.m_nKeysDown < k_kisInputMaxKeysDown)
    {
        input.m_keysDown[input.m_nKeysDown++] = character;
    }
}

// Every key up, when the app loses the keyboard and would not hear them go up.
inline void kisInputReleaseKeys(kisInput& input)
{
    input.m_nKeysDown = 0;
}

inline void kisInputPan(kisInput& input, float dx, float dy)
{
    input.m_pan += kisVec2(dx, dy);
}

inline void kisInputZoom(kisInput& input, float factor)
{
    input.m_zoom *= factor;
}

inline void kisInputRotate(kisInput& input, float angle)
{
    input.m_rotate += angle;
}

// A drag begins, by a finger that landed at (x, y) in the view, moves by view heights, and ends.
inline void kisInputDragBegin(kisInput& input, float x, float y)
{
    input.m_bDragging = true;
    input.m_bDragEnded = false;
    input.m_bDragCancelled = false;
    input.m_dragStart = kisVec2(x, y);
    input.m_drag = kisVec2(0.0f);
}

inline void kisInputDragMove(kisInput& input, float dx, float dy)
{
    if(input.m_bDragging && !input.m_bDragEnded)
    {
        input.m_drag += kisVec2(dx, dy);
    }
}

inline void kisInputDragEnd(kisInput& input)
{
    input.m_bDragEnded = input.m_bDragging;
}

// The drag ends because another finger joined it, or a gesture took it over.
inline void kisInputDragCancel(kisInput& input)
{
    if(input.m_bDragging && !input.m_bDragEnded)
    {
        input.m_bDragEnded = true;
        input.m_bDragCancelled = true;
    }
}

//--------------------------------------------------------------------------
// Makes this frame's drag, if any, pan the view. The finger then holds the ground rather than pointing
// at it, so the pointer leaves the view. Call it before the camera and the pointer are used.
//--------------------------------------------------------------------------
inline void kisInputDragPans(kisInput& input)
{
    if(input.m_bDragging)
    {
        input.m_pan += input.m_drag;
        input.m_drag = kisVec2(0.0f);
        input.m_bPointerInView = false;
    }
}

//--------------------------------------------------------------------------
// Forgets what happened this frame, keeping what is held down. Call it after the game's update.
//--------------------------------------------------------------------------
inline void kisInputEndFrame(kisInput& input)
{
    for(uint32_t i = 0; i < (uint32_t)kisPointerButton::Count; ++i)
    {
        input.m_bButtonPressed[i] = false;
        input.m_bButtonReleased[i] = false;
    }
    input.m_nKeysPressed = 0;
    input.m_bPointerCaptured = false;
    input.m_pan = kisVec2(0.0f);
    input.m_zoom = 1.0f;
    input.m_rotate = 0.0f;
    input.m_drag = kisVec2(0.0f);
    if(input.m_bDragEnded)
    {
        input.m_bDragging = false;
        input.m_bDragEnded = false;
        input.m_bDragCancelled = false;
    }
}
