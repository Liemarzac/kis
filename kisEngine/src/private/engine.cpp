#include "engine.h"

#include <kisCore/kisCore.h>
#include <kisCore/kisMem.h>
#include <kisCore/kisTime.h>
#include <kisGraphics/kisGraphics.h>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisEngine
{
    kisModel m_model;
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
    kisGraphicsLoadModel("editor/plane.kmesh", g_kisEngine->m_model);

    // World axes at the origin, over the scene.
    g_kisEngine->m_gizmoMesh = kisGraphicsCreateAxisGizmoMesh();
    g_kisEngine->m_gizmoMaterial = kisGraphicsCreateVertexColorMaterial();
    g_kisEngine->m_gizmoInstance = kisGraphicsAddMeshInstance(g_kisEngine->m_gizmoMesh, g_kisEngine->m_gizmoMaterial, kisRenderLayer::Overlay);
    kisGraphicsGetMeshInstance(g_kisEngine->m_gizmoInstance).m_orientation = glm::scale(kisMatrix4(1.0f), kisVec3(0.4f));
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineShutdown()
{
    kisGraphicsRemoveMeshInstance(g_kisEngine->m_gizmoInstance);
    kisGraphicsDestroyMaterial(g_kisEngine->m_gizmoMaterial);
    kisGraphicsDestroyMesh(g_kisEngine->m_gizmoMesh);

    kisGraphicsDestroyModel(g_kisEngine->m_model);

    KIS_DELETE(g_kisEngine);

    KIS_MEM_SCOPE_END(kisMemTag::App);

    kisGraphicsShutdown();
    kisCoreShutdown();
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineRender()
{
    static kisTime startTime = kisTimeNow();
    const double elapsed = kisTimeDelta(startTime, kisTimeNow());
    const float zRot = kisDegToRad((float)(90.0 * elapsed));

    kisGraphicsSetModelOrientation(g_kisEngine->m_model, glm::rotate(kisMatrix4(1.0f), zRot, kisVec3(0.0f, 0.0f, 1.0f)));

    kisGraphicsRender();
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineResize(unsigned int width, unsigned int height)
{
    kisGraphicsResize(width, height);
}
