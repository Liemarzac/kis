#include "UnitCpp/UnitCpp.h"
#include <kisEngine/kisInput.h>
#include <kisEngine/kisToolbarLayout.h>

//--------------------------------------------------------------------------
// The bar is centred at the bottom of the view, its buttons in a row inside it, sized in points.
//--------------------------------------------------------------------------
TEST(Toolbar, LayoutCentredAtBottom)
{
    const float scale = 2.0f;
    kisScreenRect buttons[5];
    const kisScreenRect bar = kisToolbarLayout(1600.0f, 1200.0f, scale, 5, buttons);

    TEST_APPROX_EQUAL(bar.m_max.y, 1200.0f - k_kisToolbarBottomMargin * scale, 1e-3f);
    TEST_APPROX_EQUAL(bar.m_min.x + bar.m_max.x, 1600.0f, 1.0f);
    TEST_APPROX_EQUAL(buttons[0].m_max.x - buttons[0].m_min.x, k_kisToolbarButtonSize * scale, 1e-3f);

    for(uint32_t i = 0; i < 5; ++i)
    {
        TEST_TRUE(buttons[i].m_min.x >= bar.m_min.x && buttons[i].m_max.x <= bar.m_max.x);
        TEST_TRUE(buttons[i].m_min.y >= bar.m_min.y && buttons[i].m_max.y <= bar.m_max.y);
        if(i > 0)
        {
            TEST_TRUE(buttons[i].m_min.x > buttons[i - 1].m_max.x);
        }
    }

    const kisVec2 centre = (buttons[2].m_min + buttons[2].m_max) * 0.5f;
    TEST_TRUE(kisScreenRectContains(buttons[2], centre));
    TEST_FALSE(kisScreenRectContains(buttons[1], centre));
    TEST_FALSE(kisScreenRectContains(bar, kisVec2(800.0f, 100.0f)));
}

//--------------------------------------------------------------------------
// A press is seen for one frame; the pointer is the game's unless the interface captures it.
//--------------------------------------------------------------------------
TEST(Toolbar, InputFrame)
{
    kisInput input;
    kisInputPointerMove(input, 0.5f, 0.5f);
    kisInputPointerButton(input, kisPointerButton::Primary, true);
    kisInputKey(input, 'R');
    TEST_TRUE(kisInputButtonPressed(input, kisPointerButton::Primary));
    TEST_TRUE(kisInputKeyPressed(input, 'r'));
    TEST_TRUE(kisInputPointerForGame(input));

    input.m_bPointerCaptured = true;
    TEST_FALSE(kisInputPointerForGame(input));

    kisInputEndFrame(input);
    TEST_FALSE(kisInputButtonPressed(input, kisPointerButton::Primary));
    TEST_TRUE(input.m_bButtonDown[(uint32_t)kisPointerButton::Primary]);
    TEST_FALSE(kisInputKeyPressed(input, 'r'));
    TEST_TRUE(kisInputPointerForGame(input));
}

//--------------------------------------------------------------------------
// A row 1 bar sits just above the row 0 bar, a gap between them.
//--------------------------------------------------------------------------
TEST(Toolbar, SecondRowAbove)
{
    kisScreenRect buttons0[5];
    kisScreenRect buttons1[4];
    const kisScreenRect bar0 = kisToolbarLayout(800.0f, 600.0f, 2.0f, 5, buttons0);
    const kisScreenRect bar1 = kisToolbarLayout(800.0f, 600.0f, 2.0f, 4, buttons1, 1);
    TEST_APPROX_EQUAL(bar1.m_max.y, bar0.m_min.y - k_kisToolbarGap * 2.0f, 1e-3f);
    TEST_APPROX_EQUAL(bar1.m_max.y - bar1.m_min.y, bar0.m_max.y - bar0.m_min.y, 1e-3f);
    TEST_APPROX_EQUAL(bar1.m_min.x + bar1.m_max.x, 800.0f, 1.0f);
}

//--------------------------------------------------------------------------
// A bar too wide for the view, seven buttons on a phone held upright, shrinks to fit; the row above it
// still clears it.
//--------------------------------------------------------------------------
TEST(Toolbar, NarrowViewShrinksBar)
{
    const float scale = 3.0f;
    const float width = 390.0f * scale;
    const float height = 844.0f * scale;
    kisScreenRect buttons0[7];
    kisScreenRect buttons1[4];
    const kisScreenRect bar0 = kisToolbarLayout(width, height, scale, 7, buttons0);
    const kisScreenRect bar1 = kisToolbarLayout(width, height, scale, 4, buttons1, 1);
    TEST_TRUE(bar0.m_min.x >= -1.0f && bar0.m_max.x <= width + 1.0f);
    TEST_TRUE(buttons0[0].m_min.x > 0.0f && buttons0[6].m_max.x < width);
    TEST_APPROX_EQUAL(bar0.m_max.y, height - k_kisToolbarBottomMargin * scale, 1e-2f);
    TEST_TRUE(bar1.m_max.y < bar0.m_min.y);
}

//--------------------------------------------------------------------------
// Bars at the sides stay in the view, clear of each other and of the four-button row on a phone.
//--------------------------------------------------------------------------
TEST(Toolbar, SideBars)
{
    const float scale = 3.0f;
    const float width = 390.0f * scale;
    const float height = 844.0f * scale;
    kisScreenRect button;
    kisScreenRect buttons[4];
    const kisScreenRect left = kisToolbarLayout(width, height, scale, 1, &button, 2, kisToolbarAlign::Left);
    const kisScreenRect right = kisToolbarLayout(width, height, scale, 1, &button, 2, kisToolbarAlign::Right);
    const kisScreenRect centre = kisToolbarLayout(width, height, scale, 1, &button, 2);
    const kisScreenRect row1 = kisToolbarLayout(width, height, scale, 4, buttons, 1);
    TEST_APPROX_EQUAL(left.m_min.x, k_kisToolbarSideMargin * scale, 1e-3f);
    TEST_APPROX_EQUAL(right.m_max.x, width - k_kisToolbarSideMargin * scale, 1e-2f);
    TEST_TRUE(left.m_max.x < centre.m_min.x && centre.m_max.x < right.m_min.x);
    TEST_TRUE(left.m_max.y < row1.m_min.y);
}

//--------------------------------------------------------------------------
// A bar moved to the top is just below the inset, its button still inside it.
//--------------------------------------------------------------------------
TEST(Toolbar, TopBar)
{
    const float scale = 3.0f;
    kisScreenRect button;
    kisScreenRect bar = kisToolbarLayout(1170.0f, 2532.0f, scale, 1, &button, 0, kisToolbarAlign::Left);
    const float height = bar.m_max.y - bar.m_min.y;
    kisToolbarLayoutMoveToTop(bar, &button, 1, scale, 150.0f);
    TEST_APPROX_EQUAL(bar.m_min.y, 150.0f + k_kisToolbarTopMargin * scale, 1e-3f);
    TEST_APPROX_EQUAL(bar.m_max.y - bar.m_min.y, height, 1e-3f);
    TEST_APPROX_EQUAL(button.m_min.y, bar.m_min.y + k_kisToolbarGap * scale, 1e-3f);
    TEST_TRUE(button.m_max.y < bar.m_max.y);
}
