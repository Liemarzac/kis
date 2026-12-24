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

//--------------------------------------------------------------------------
// What the player did since the previous frame, from the app's pointer and key events. The pointer's
// position is in the view, from (0, 0) at its top left to (1, 1) at its bottom right.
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
    if(character >= 'A' && character <= 'Z')
    {
        character += 'a' - 'A';
    }
    if(input.m_nKeysPressed < k_kisInputMaxKeysPerFrame)
    {
        input.m_keysPressed[input.m_nKeysPressed++] = character;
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
}
