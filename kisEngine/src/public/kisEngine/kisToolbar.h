#pragma once

#include <kisCore/kisFixedArray.h>
#include <kisEngine/kisToolbarLayout.h>
#include <kisEngine/kisWorld.h>

const uint32_t k_kisToolbarMaxButtons = 8;
const uint32_t k_kisToolbarNoButton = UINT32_MAX;

//--------------------------------------------------------------------------
// A toolbar: a row of icon buttons on a dark bar at the bottom of the view, in the screen layer, one
// of them selected (outlined). A disabled button is dimmed and cannot be selected. Clicking or tapping
// a button selects it; the pointer over the bar is the toolbar's, not the game's. A toolbar in row 1
// sits just above one in row 0, for choices that belong to a button of the row below; a hidden toolbar
// is neither drawn nor pressed. The buttons of a momentary toolbar act when pressed rather than being
// selected: none is outlined, and a long press or right click presses them too.
//--------------------------------------------------------------------------
struct kisToolbar
{
    struct Button
    {
        kisTextureHandle m_icon;
        kisMaterialHandle m_enabledMaterial;
        kisMaterialHandle m_disabledMaterial;
        kisMeshInstanceHandle m_instance;
        bool m_bEnabled;
    };

    kisFixedArray<Button, k_kisToolbarMaxButtons> m_buttons;
    uint32_t m_selected = 0;
    uint32_t m_row = 0;
    kisToolbarAlign m_align = kisToolbarAlign::Centre;
    bool m_bTop = false;                // At the top of the view, not in a row at the bottom.
    bool m_bVisible = true;
    bool m_bMomentary = false;
    kisMeshHandle m_iconMesh;           // A unit square with UVs.
    kisMeshHandle m_barMesh;            // A unit square, dark.
    kisMeshHandle m_selectedMesh;       // A unit square, bright.
    kisMaterialHandle m_colorMaterial;
    kisMeshInstanceHandle m_barInstance;
    kisMeshInstanceHandle m_selectedInstance;
};

//--------------------------------------------------------------------------
// Creates a toolbar with a button per icon (built .ktex paths, relative to the data folder), all
// enabled, the first selected. Returns false, and logs why, if an icon cannot be loaded; toolbar_out
// is then left empty.
//--------------------------------------------------------------------------
bool kisToolbarCreate(const char* const* iconPaths, uint32_t nButtons, kisToolbar& toolbar_out);
void kisToolbarDestroy(kisToolbar& toolbar);

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisToolbarSetEnabled(kisToolbar& toolbar, uint32_t button, bool bEnabled);
void kisToolbarSelect(kisToolbar& toolbar, uint32_t button);       // Ignored if the button is disabled.
void kisToolbarSetVisible(kisToolbar& toolbar, bool bVisible);

//--------------------------------------------------------------------------
// Whether a point of the view, from (0, 0) at its top left to (1, 1) at its bottom right, is over the bar.
//--------------------------------------------------------------------------
bool kisToolbarContains(const kisWorld& world, const kisToolbar& toolbar, const kisVec2& point);

//--------------------------------------------------------------------------
// Lays the toolbar out for the view and acts on this frame's input: a press on an enabled button
// selects it. If the pointer is over the bar, marks the input's pointer as captured, so the game leaves
// it alone. Call it before the game reads the pointer. Returns the button pressed this frame, or
// k_kisToolbarNoButton.
//--------------------------------------------------------------------------
uint32_t kisToolbarUpdate(kisWorld& world, kisToolbar& toolbar);
