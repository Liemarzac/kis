#pragma once

#include <kisCore/kisCore.h>
#include <kisCore/kisMath.h>

//--------------------------------------------------------------------------
// A rectangle of the view in pixels, from its top left, Y down.
//--------------------------------------------------------------------------
struct kisScreenRect
{
    kisVec2 m_min = kisVec2(0.0f);
    kisVec2 m_max = kisVec2(0.0f);
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
inline bool kisScreenRectContains(const kisScreenRect& rect, kisVec2 point)
{
    return point.x >= rect.m_min.x && point.x < rect.m_max.x && point.y >= rect.m_min.y && point.y < rect.m_max.y;
}

// Sizes of the toolbar, in points: pixels on a screen of content scale 1.
const float k_kisToolbarButtonSize = 56.0f;
const float k_kisToolbarGap = 8.0f;                 // Between buttons, and between them and the bar's edge.
const float k_kisToolbarBottomMargin = 12.0f;       // Under the bar.
const float k_kisToolbarSelectedBorder = 4.0f;      // Around the selected button.

//--------------------------------------------------------------------------
// A row of square buttons on a bar, centred at the bottom of a view of width x height pixels, whose
// screen has contentScale pixels per point; row 1 is a bar just above a row 0 bar, and so on. Fills
// buttons_out (nButtons rectangles, left to right) and returns the bar's rectangle.
//--------------------------------------------------------------------------
inline kisScreenRect kisToolbarLayout(float width, float height, float contentScale, uint32_t nButtons, kisScreenRect* buttons_out, uint32_t row = 0)
{
    const float button = k_kisToolbarButtonSize * contentScale;
    const float gap = k_kisToolbarGap * contentScale;
    const float barWidth = nButtons * button + (nButtons + 1) * gap;
    const float barHeight = button + 2.0f * gap;

    kisScreenRect bar;
    const float rowOffset = row * (barHeight + gap);
    bar.m_min = kisVec2(floorf((width - barWidth) * 0.5f), height - k_kisToolbarBottomMargin * contentScale - barHeight - rowOffset);
    bar.m_max = bar.m_min + kisVec2(barWidth, barHeight);

    for(uint32_t i = 0; i < nButtons; ++i)
    {
        buttons_out[i].m_min = bar.m_min + kisVec2(gap + i * (button + gap), gap);
        buttons_out[i].m_max = buttons_out[i].m_min + kisVec2(button);
    }
    return bar;
}
