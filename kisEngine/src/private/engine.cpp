#include "engine.h"

#include <kisCore/kisCore.h>
#include <kisCore/kisMem.h>
#include <kisCore/kisTime.h>
#include <kisGraphics/kisGraphics.h>

//--------------------------------------------------------------------------
// What a UK four-aspect colour-light signal shows, from most to least restrictive.
//--------------------------------------------------------------------------
enum class kisSignalAspect : uint32_t
{
    Red,
    Yellow,
    DoubleYellow,
    Green,
    Count
};

//--------------------------------------------------------------------------
// Submeshes of signal/signal.kmesh, in the order of the objects in data/signal/signal.blend.
//--------------------------------------------------------------------------
enum kisSignalSubmesh : uint32_t
{
    kisSignalSubmesh_Body,
    kisSignalSubmesh_LampRed,
    kisSignalSubmesh_LampYellow,
    kisSignalSubmesh_LampGreen,
    kisSignalSubmesh_LampYellowTop,
    kisSignalSubmesh_IdPlate,
    kisSignalSubmesh_Count
};

const uint32_t k_kisSignalNumLamps = kisSignalSubmesh_LampYellowTop - kisSignalSubmesh_LampRed + 1;
const float k_kisSignalLampLitIntensity = 1.6f;
const float k_kisSignalLampDarkIntensity = 0.12f;

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisSignal
{
    kisModel m_model;
    kisMaterialHandle m_litMaterials[k_kisSignalNumLamps];
    kisMaterialHandle m_darkMaterials[k_kisSignalNumLamps];
    kisSignalAspect m_aspect;
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisEngine
{
    kisSignal m_signal;
    bool m_bSignalLoaded;
    kisMeshHandle m_gizmoMesh;
    kisMaterialHandle m_gizmoMaterial;
    kisMeshInstanceHandle m_gizmoInstance;
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static kisEngine* g_kisEngine = nullptr;

//--------------------------------------------------------------------------
// Lights the lamps of the aspect by giving them their lit material, and darkens the others.
//--------------------------------------------------------------------------
static void kisSignalSetAspect(kisSignal& signal, kisSignalAspect aspect)
{
    const bool bLit[k_kisSignalNumLamps] = {
        aspect == kisSignalAspect::Red,                                                 // Red
        aspect == kisSignalAspect::Yellow || aspect == kisSignalAspect::DoubleYellow,   // Yellow
        aspect == kisSignalAspect::Green,                                               // Green
        aspect == kisSignalAspect::DoubleYellow,                                        // Top yellow
    };

    for(uint32_t iLamp = 0; iLamp < k_kisSignalNumLamps; ++iLamp)
    {
        kisMeshInstance& instance = kisGraphicsGetMeshInstance(signal.m_model.m_meshInstanceHandles[kisSignalSubmesh_LampRed + iLamp]);
        instance.m_materialHandle = bLit[iLamp] ? signal.m_litMaterials[iLamp] : signal.m_darkMaterials[iLamp];
    }
    signal.m_aspect = aspect;
}

//--------------------------------------------------------------------------
// Loads the signal and makes a lit and a dark emissive material per lamp, from the lamp's texture.
//--------------------------------------------------------------------------
static bool kisSignalLoad(kisSignal& signal)
{
    if(!kisGraphicsLoadModel("signal/signal.kmesh", signal.m_model))
    {
        return false;
    }

    if(signal.m_model.m_meshHandles.num() != kisSignalSubmesh_Count)
    {
        kisLogError("signal/signal.kmesh: %u submeshes, expected %u", signal.m_model.m_meshHandles.num(), (uint32_t)kisSignalSubmesh_Count);
        kisGraphicsDestroyModel(signal.m_model);
        return false;
    }

    for(uint32_t iLamp = 0; iLamp < k_kisSignalNumLamps; ++iLamp)
    {
        const kisTextureHandle texture = kisGraphicsGetMaterialTexture(signal.m_model.m_materialHandles[kisSignalSubmesh_LampRed + iLamp]);
        signal.m_litMaterials[iLamp] = kisGraphicsCreateEmissiveMaterial(texture, k_kisSignalLampLitIntensity);
        signal.m_darkMaterials[iLamp] = kisGraphicsCreateEmissiveMaterial(texture, k_kisSignalLampDarkIntensity);
    }

    kisSignalSetAspect(signal, kisSignalAspect::Red);
    return true;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static void kisSignalDestroy(kisSignal& signal)
{
    for(uint32_t iLamp = 0; iLamp < k_kisSignalNumLamps; ++iLamp)
    {
        kisGraphicsDestroyMaterial(signal.m_litMaterials[iLamp]);
        kisGraphicsDestroyMaterial(signal.m_darkMaterials[iLamp]);
    }
    kisGraphicsDestroyModel(signal.m_model);
}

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
    // The railway signal, modelled in metres: scaled down, centred right of the axis gizmo, and tilted
    // back 45 degrees about X so its lamps (+Y in the model) face the camera, which looks down at 45.
    g_kisEngine->m_bSignalLoaded = kisSignalLoad(g_kisEngine->m_signal);
    if(g_kisEngine->m_bSignalLoaded)
    {
        const float scale = 0.18f;
        kisMatrix4 orientation = glm::translate(kisMatrix4(1.0f), kisVec3(-0.3f, 0.0f, 0.0f));
        orientation = glm::rotate(orientation, kisDegToRad(45.0f), kisVec3(1.0f, 0.0f, 0.0f));
        orientation = glm::scale(orientation, kisVec3(scale));
        orientation = glm::translate(orientation, kisVec3(0.0f, 0.0f, -2.55f));     // Half the signal's height.
        kisGraphicsSetModelOrientation(g_kisEngine->m_signal.m_model, orientation);
    }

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

    if(g_kisEngine->m_bSignalLoaded)
    {
        kisSignalDestroy(g_kisEngine->m_signal);
    }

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

    // The signal steps through its aspects every two seconds.
    if(g_kisEngine->m_bSignalLoaded)
    {
        const kisSignalAspect aspect = (kisSignalAspect)((uint64_t)(elapsed / 2.0) % (uint64_t)kisSignalAspect::Count);
        if(aspect != g_kisEngine->m_signal.m_aspect)
        {
            kisSignalSetAspect(g_kisEngine->m_signal, aspect);
        }
    }

    kisGraphicsRender();
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEngineResize(unsigned int width, unsigned int height)
{
    kisGraphicsResize(width, height);
}
