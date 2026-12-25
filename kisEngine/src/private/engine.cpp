#include "engine.h"

#include <kisCore/kisCore.h>
#include <kisCore/kisMem.h>
#include <kisCore/kisTime.h>
#include <kisEngine/kisWorld.h>
#include <kisGraphics/kisGraphics.h>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisEngine
{
    kisWorld* m_world;
    kisTime m_lastFrameTime;
    kisMeshHandle m_gizmoMesh;
    kisMaterialHandle m_gizmoMaterial;
    kisMeshInstanceHandle m_gizmoInstance;
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static kisEngine* g_kisEngine = nullptr;

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineInit(const kisEngineInitParams* params)
{
    kisCoreInitParams coreInitParams;
    coreInitParams.m_dataPath = params->m_dataPath;
    kisCoreInit(coreInitParams);

    kisGraphicsInit(params->m_metalLayer);

    KIS_MEM_SCOPE_BEGIN(kisMemTag::App);

    g_kisEngine = KIS_NEW(kisMemTag::App, "engine") kisEngine();
    g_kisEngine->m_world = kisWorldCreate(params->m_game);
    g_kisEngine->m_lastFrameTime = kisTimeNow();

    // World axes at the origin, one metre long, over the scene.
    g_kisEngine->m_gizmoMesh = kisGraphicsCreateAxisGizmoMesh();
    g_kisEngine->m_gizmoMaterial = kisGraphicsCreateVertexColorMaterial();
    g_kisEngine->m_gizmoInstance = kisGraphicsAddMeshInstance(g_kisEngine->m_gizmoMesh, g_kisEngine->m_gizmoMaterial, kisRenderLayer::Overlay);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineShutdown()
{
    kisGraphicsRemoveMeshInstance(g_kisEngine->m_gizmoInstance);
    kisGraphicsDestroyMaterial(g_kisEngine->m_gizmoMaterial);
    kisGraphicsDestroyMesh(g_kisEngine->m_gizmoMesh);

    kisWorldDestroy(g_kisEngine->m_world);

    KIS_DELETE(g_kisEngine);

    KIS_MEM_SCOPE_END(kisMemTag::App);

    kisGraphicsShutdown();
    kisCoreShutdown();
}

//--------------------------------------------------------------------------
// One frame: the game and the world advance by the time since the previous frame, then are drawn.
//--------------------------------------------------------------------------
void kisEngineRender()
{
    const kisTime now = kisTimeNow();
    const float dt = (float)kisTimeDelta(g_kisEngine->m_lastFrameTime, now);
    g_kisEngine->m_lastFrameTime = now;

    kisWorldUpdate(g_kisEngine->m_world, dt);
    kisGraphicsRender();
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineResize(unsigned int width, unsigned int height)
{
    kisGraphicsResize(width, height);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEnginePointerMove(float x, float y)
{
    if(g_kisEngine != nullptr)
    {
        kisInputPointerMove(kisWorldGetInput(*g_kisEngine->m_world), x, y);
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEnginePointerExit(void)
{
    if(g_kisEngine != nullptr)
    {
        kisInputPointerExit(kisWorldGetInput(*g_kisEngine->m_world));
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEnginePointerButton(unsigned int button, int down)
{
    if(g_kisEngine != nullptr && button < (unsigned int)kisPointerButton::Count)
    {
        kisInputPointerButton(kisWorldGetInput(*g_kisEngine->m_world), (kisPointerButton)button, down != 0);
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineKey(unsigned int character)
{
    if(g_kisEngine != nullptr)
    {
        kisInputKey(kisWorldGetInput(*g_kisEngine->m_world), character);
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineKeyState(unsigned int character, int down)
{
    if(g_kisEngine != nullptr)
    {
        kisInputKeyState(kisWorldGetInput(*g_kisEngine->m_world), character, down != 0);
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineReleaseKeys(void)
{
    if(g_kisEngine != nullptr)
    {
        kisInputReleaseKeys(kisWorldGetInput(*g_kisEngine->m_world));
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEnginePan(float dx, float dy)
{
    if(g_kisEngine != nullptr)
    {
        kisInputPan(kisWorldGetInput(*g_kisEngine->m_world), dx, dy);
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineZoom(float factor)
{
    if(g_kisEngine != nullptr && factor > 0.0f)
    {
        kisInputZoom(kisWorldGetInput(*g_kisEngine->m_world), factor);
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineRotate(float angle)
{
    if(g_kisEngine != nullptr)
    {
        kisInputRotate(kisWorldGetInput(*g_kisEngine->m_world), angle);
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineDragBegin(float x, float y)
{
    if(g_kisEngine != nullptr)
    {
        kisInputDragBegin(kisWorldGetInput(*g_kisEngine->m_world), x, y);
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineDragMove(float dx, float dy)
{
    if(g_kisEngine != nullptr)
    {
        kisInputDragMove(kisWorldGetInput(*g_kisEngine->m_world), dx, dy);
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineDragEnd(void)
{
    if(g_kisEngine != nullptr)
    {
        kisInputDragEnd(kisWorldGetInput(*g_kisEngine->m_world));
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineDragCancel(void)
{
    if(g_kisEngine != nullptr)
    {
        kisInputDragCancel(kisWorldGetInput(*g_kisEngine->m_world));
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineSetContentScale(float contentScale)
{
    if(g_kisEngine != nullptr)
    {
        kisWorldSetContentScale(*g_kisEngine->m_world, contentScale);
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineSetTopInset(float topInset)
{
    if(g_kisEngine != nullptr)
    {
        kisWorldSetTopInset(*g_kisEngine->m_world, topInset);
    }
}
