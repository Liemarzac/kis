#include "kisEditor.h"

#include <kisCore/kisCore.h>
#include <kisCore/kisStringANSIStatic.h>
#include <kisCore/kisArray.h>
#include <kisCore/kisBuffer.h>
#include <kisCore/kisFile.h>
#include <kisCore/kisFixedArray.h>
#include <kisGraphics/kisGraphics.h>
#include <kisBuilder/kisBuilder.h>

#include <unistd.h>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisEditor
{
    kisModel m_model;
    kisMeshHandle m_gizmoMesh;
    kisMaterialHandle m_gizmoMaterial;
    kisMeshInstanceHandle m_gizmoInstance;
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisEditor* g_kisEditor = nullptr;

//--------------------------------------------------------------------------
// Where the editor's built data goes: the folder to give kisCoreInit, which appends "/data".
//--------------------------------------------------------------------------
static bool kisEditorBuiltDataRoot(kisFilePathString& builtRoot_out)
{
    char cacheDir[k_kisCoreMaxPathSize];
    if(confstr(_CS_DARWIN_USER_CACHE_DIR, cacheDir, sizeof(cacheDir)) == 0)
    {
        kisLogError("kisEditor: cannot find the cache folder");
        return false;
    }

    builtRoot_out.concat("%skis/macosx", cacheDir);
    return true;
}

//--------------------------------------------------------------------------
// Builds the bundle's source data for macOS into builtRoot/data, so the editor loads the same built
// formats as the runtime. kisCore must be initialized: the builder allocates through kisMem.
//--------------------------------------------------------------------------
static bool kisEditorBuildData(const char* bundlePath, const char* builtRoot)
{
    kisFilePathString sourceDir;
    sourceDir.concat("%s/data", bundlePath);

    kisFilePathString outputDir;
    outputDir.concat("%s/data", builtRoot);

    kisBuilderParams params;
    params.m_sourceDir = sourceDir.c_str();
    params.m_outputDir = outputDir.c_str();
    params.m_platform = kisBuilderFindPlatform("macosx");

    return kisBuilderBuild(params).succeeded();
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEditorInit(const kisEditorInitParams* params)
{
    kisFilePathString builtRoot;
    const bool bFoundCache = kisEditorBuiltDataRoot(builtRoot);
    KIS_LOG_ASSERT(bFoundCache, "kisEditor: no cache folder for the built data");

    kisCoreInitParams coreInitParams;
    coreInitParams.m_dataPath = builtRoot.c_str();
    kisCoreInit(coreInitParams);

    const bool bDataBuilt = kisEditorBuildData(params->m_dataPath, builtRoot.c_str());
    KIS_LOG_ASSERT(bDataBuilt, "kisEditor: building the data failed, see the log above");

    kisGraphicsInit(params->m_metalLayer);

    KIS_MEM_SCOPE_BEGIN(kisMemTag::Editor);

    g_kisEditor = KIS_NEW(kisMemTag::Editor, "editor") kisEditor();
    // The railway signal, modelled in metres: scaled down, centred right of the axis gizmo, and tilted
    // back 45 degrees about X so its lamps (+Y in the model) face the camera, which looks down at 45.
    if(kisGraphicsLoadModel("signal/signal.kmesh", g_kisEditor->m_model))
    {
        const float scale = 0.18f;
        kisMatrix4 orientation = glm::translate(kisMatrix4(1.0f), kisVec3(-0.3f, 0.0f, 0.0f));
        orientation = glm::rotate(orientation, kisDegToRad(45.0f), kisVec3(1.0f, 0.0f, 0.0f));
        orientation = glm::scale(orientation, kisVec3(scale));
        orientation = glm::translate(orientation, kisVec3(0.0f, 0.0f, -2.55f));     // Half the signal's height.
        kisGraphicsSetModelOrientation(g_kisEditor->m_model, orientation);
    }

    // World axes at the origin, over the scene.
    g_kisEditor->m_gizmoMesh = kisGraphicsCreateAxisGizmoMesh();
    g_kisEditor->m_gizmoMaterial = kisGraphicsCreateVertexColorMaterial();
    g_kisEditor->m_gizmoInstance = kisGraphicsAddMeshInstance(g_kisEditor->m_gizmoMesh, g_kisEditor->m_gizmoMaterial, kisRenderLayer::Overlay);
    kisGraphicsGetMeshInstance(g_kisEditor->m_gizmoInstance).m_orientation = glm::scale(kisMatrix4(1.0f), kisVec3(0.4f));
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEditorShutdown()
{
    kisGraphicsRemoveMeshInstance(g_kisEditor->m_gizmoInstance);
    kisGraphicsDestroyMaterial(g_kisEditor->m_gizmoMaterial);
    kisGraphicsDestroyMesh(g_kisEditor->m_gizmoMesh);

    kisGraphicsDestroyModel(g_kisEditor->m_model);

    KIS_DELETE(g_kisEditor);
    g_kisEditor = nullptr;

    KIS_MEM_SCOPE_END(kisMemTag::Editor);

    kisGraphicsShutdown();
    kisCoreShutdown();
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEditorRender()
{
    kisGraphicsRender();
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEditorResize(unsigned int width, unsigned int height)
{
    kisGraphicsResize(width, height);
}

