#include <kisEngine/kisToolbar.h>

#include <kisCore/kisCore.h>

const float k_kisToolbarDisabledIntensity = 0.3f;

// Depth in the screen layer: the icons over the selection outline over the bar.
const float k_kisToolbarBarZ = 0.9f;
const float k_kisToolbarSelectedZ = 0.8f;
const float k_kisToolbarIconZ = 0.7f;

//--------------------------------------------------------------------------
// A square from (0, 0) to (1, 1), facing the viewer in the screen layer, in one color, with UVs from
// (0, 0) at its top left. Vertex color materials shade by normal: it faces their light, so the color
// is shown as it is.
//--------------------------------------------------------------------------
static kisMeshHandle kisToolbarCreateSquare(kisVec3 color)
{
    const kisVec3 normal = glm::normalize(kisVec3(0.4f, 0.6f, 1.0f));
    const float corners[4][2] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
    kisVertex_XYZ_UV_Color_Normal_Tangent_Bitangent vertices[4] = {};
    for(uint32_t i = 0; i < 4; ++i)
    {
        kisVertex_XYZ_UV_Color_Normal_Tangent_Bitangent& v = vertices[i];
        v.m_position[0] = corners[i][0];
        v.m_position[1] = corners[i][1];
        v.m_uv[0] = corners[i][0];
        v.m_uv[1] = corners[i][1];
        v.m_color[0] = color.x;
        v.m_color[1] = color.y;
        v.m_color[2] = color.z;
        v.m_normal[0] = normal.x;
        v.m_normal[1] = normal.y;
        v.m_normal[2] = normal.z;
        v.m_tangent[0] = 1.0f;
        v.m_bitangent[1] = 1.0f;
    }
    uint16_t indices[6] = {0, 2, 1, 0, 3, 2};
    return kisGraphicsCreateMesh(vertices, 4, indices, 6, kisIndexBufferType::U16);
}

//--------------------------------------------------------------------------
// The orientation placing the unit square on the rectangle, at depth z.
//--------------------------------------------------------------------------
static kisMatrix4 kisToolbarRectOrientation(const kisScreenRect& rect, float z)
{
    kisMatrix4 orientation = glm::translate(kisMatrix4(1.0f), kisVec3(rect.m_min, z));
    return glm::scale(orientation, kisVec3(rect.m_max - rect.m_min, 1.0f));
}

//--------------------------------------------------------------------------
// Frees the buttons' icons and materials.
//--------------------------------------------------------------------------
static void kisToolbarFreeButtons(kisToolbar& toolbar)
{
    for(kisToolbar::Button& button : toolbar.m_buttons)
    {
        kisGraphicsDestroyMaterial(button.m_enabledMaterial);
        kisGraphicsDestroyMaterial(button.m_disabledMaterial);
        kisGraphicsDestroyTexture(button.m_icon);
    }
    toolbar.m_buttons.empty();
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisToolbarCreate(const char* const* iconPaths, uint32_t nButtons, kisToolbar& toolbar_out)
{
    KIS_ASSERT(nButtons > 0 && nButtons <= k_kisToolbarMaxButtons && toolbar_out.m_buttons.num() == 0);
    for(uint32_t i = 0; i < nButtons; ++i)
    {
        kisToolbar::Button button = {};
        if(!kisGraphicsLoadTexture(iconPaths[i], button.m_icon))
        {
            kisToolbarFreeButtons(toolbar_out);
            return false;
        }
        button.m_enabledMaterial = kisGraphicsCreateEmissiveMaterial(button.m_icon, 1.0f);
        button.m_disabledMaterial = kisGraphicsCreateEmissiveMaterial(button.m_icon, k_kisToolbarDisabledIntensity);
        button.m_bEnabled = true;
        toolbar_out.m_buttons.add(button);
    }

    toolbar_out.m_iconMesh = kisToolbarCreateSquare(kisVec3(1.0f));
    toolbar_out.m_barMesh = kisToolbarCreateSquare(kisVec3(0.10f, 0.11f, 0.13f));
    toolbar_out.m_selectedMesh = kisToolbarCreateSquare(kisVec3(1.0f, 0.82f, 0.25f));
    toolbar_out.m_colorMaterial = kisGraphicsCreateVertexColorMaterial();
    toolbar_out.m_barInstance = kisGraphicsAddMeshInstance(toolbar_out.m_barMesh, toolbar_out.m_colorMaterial, kisRenderLayer::Screen);
    toolbar_out.m_selectedInstance = kisGraphicsAddMeshInstance(toolbar_out.m_selectedMesh, toolbar_out.m_colorMaterial, kisRenderLayer::Screen);
    for(kisToolbar::Button& button : toolbar_out.m_buttons)
    {
        button.m_instance = kisGraphicsAddMeshInstance(toolbar_out.m_iconMesh, button.m_enabledMaterial, kisRenderLayer::Screen);
    }
    toolbar_out.m_selected = 0;
    return true;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisToolbarDestroy(kisToolbar& toolbar)
{
    for(kisToolbar::Button& button : toolbar.m_buttons)
    {
        kisGraphicsRemoveMeshInstance(button.m_instance);
    }
    kisToolbarFreeButtons(toolbar);

    kisGraphicsRemoveMeshInstance(toolbar.m_barInstance);
    kisGraphicsRemoveMeshInstance(toolbar.m_selectedInstance);
    kisGraphicsDestroyMaterial(toolbar.m_colorMaterial);
    kisGraphicsDestroyMesh(toolbar.m_iconMesh);
    kisGraphicsDestroyMesh(toolbar.m_barMesh);
    kisGraphicsDestroyMesh(toolbar.m_selectedMesh);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisToolbarSetEnabled(kisToolbar& toolbar, uint32_t button, bool bEnabled)
{
    kisToolbar::Button& b = toolbar.m_buttons[button];
    b.m_bEnabled = bEnabled;
    kisGraphicsGetMeshInstance(b.m_instance).m_materialHandle = bEnabled ? b.m_enabledMaterial : b.m_disabledMaterial;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisToolbarSelect(kisToolbar& toolbar, uint32_t button)
{
    if(button < toolbar.m_buttons.num() && toolbar.m_buttons[button].m_bEnabled)
    {
        toolbar.m_selected = button;
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisToolbarSetVisible(kisToolbar& toolbar, bool bVisible)
{
    toolbar.m_bVisible = bVisible;
}

//--------------------------------------------------------------------------
// The toolbar's rectangles in the view, whose size in pixels it returns too.
//--------------------------------------------------------------------------
static kisScreenRect kisToolbarPlace(const kisWorld& world, const kisToolbar& toolbar, kisScreenRect* buttons_out, kisVec2& viewSize_out)
{
    uint32_t width, height;
    kisGraphicsGetViewSize(width, height);
    viewSize_out = kisVec2((float)width, (float)height);
    const float scale = kisWorldGetContentScale(world);
    const uint32_t nButtons = toolbar.m_buttons.num();
    kisScreenRect bar = kisToolbarLayout(viewSize_out.x, viewSize_out.y, scale, nButtons, buttons_out, toolbar.m_row, toolbar.m_align);
    if(toolbar.m_bTop)
    {
        kisToolbarLayoutMoveToTop(bar, buttons_out, nButtons, scale, kisWorldGetTopInset(world) * scale);
    }
    return bar;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisToolbarContains(const kisWorld& world, const kisToolbar& toolbar, const kisVec2& point)
{
    if(!toolbar.m_bVisible)
    {
        return false;
    }
    kisScreenRect buttons[k_kisToolbarMaxButtons];
    kisVec2 viewSize;
    const kisScreenRect bar = kisToolbarPlace(world, toolbar, buttons, viewSize);
    return kisScreenRectContains(bar, point * viewSize);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
uint32_t kisToolbarUpdate(kisWorld& world, kisToolbar& toolbar)
{
    const float scale = kisWorldGetContentScale(world);
    kisScreenRect buttons[k_kisToolbarMaxButtons];
    kisVec2 viewSize;
    kisScreenRect bar = kisToolbarPlace(world, toolbar, buttons, viewSize);

    // Hidden: every rectangle empty, so nothing is drawn or pressed.
    if(!toolbar.m_bVisible)
    {
        bar = kisScreenRect();
        for(uint32_t i = 0; i < toolbar.m_buttons.num(); ++i)
        {
            buttons[i] = kisScreenRect();
        }
    }

    // Input: the pointer in pixels.
    uint32_t pressed = k_kisToolbarNoButton;
    kisInput& input = kisWorldGetInput(world);
    const kisVec2 pointer = input.m_pointer * viewSize;
    if(toolbar.m_bVisible && input.m_bPointerInView && kisScreenRectContains(bar, pointer))
    {
        input.m_bPointerCaptured = true;
        if(kisInputButtonPressed(input, kisPointerButton::Primary) || (toolbar.m_bMomentary && kisInputButtonPressed(input, kisPointerButton::Secondary)))
        {
            for(uint32_t i = 0; i < toolbar.m_buttons.num(); ++i)
            {
                if(kisScreenRectContains(buttons[i], pointer))
                {
                    pressed = i;
                    if(!toolbar.m_bMomentary)
                    {
                        kisToolbarSelect(toolbar, i);
                    }
                }
            }
        }
    }

    // Placement.
    kisGraphicsGetMeshInstance(toolbar.m_barInstance).m_orientation = kisToolbarRectOrientation(bar, k_kisToolbarBarZ);
    const bool bOutlined = toolbar.m_bVisible && !toolbar.m_bMomentary;
    kisScreenRect selected = bOutlined ? buttons[toolbar.m_selected] : kisScreenRect();
    const float border = bOutlined ? k_kisToolbarSelectedBorder * scale : 0.0f;
    selected.m_min -= kisVec2(border);
    selected.m_max += kisVec2(border);
    kisGraphicsGetMeshInstance(toolbar.m_selectedInstance).m_orientation = kisToolbarRectOrientation(selected, k_kisToolbarSelectedZ);
    for(uint32_t i = 0; i < toolbar.m_buttons.num(); ++i)
    {
        kisGraphicsGetMeshInstance(toolbar.m_buttons[i].m_instance).m_orientation = kisToolbarRectOrientation(buttons[i], k_kisToolbarIconZ);
    }
    return pressed;
}
