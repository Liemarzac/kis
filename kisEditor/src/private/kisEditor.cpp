#include "kisEditor.h"

#include <kisCore/kisCore.h>
#include <kisCore/kisStringANSIStatic.h>
#include <kisCore/kisArray.h>
#include <kisCore/kisBuffer.h>
#include <kisCore/kisFile.h>
#include <kisCore/kisFixedArray.h>
#include <kisCore/kisMem.h>
#include <kisCore/kisTime.h>
#include <kisGraphics/kisGraphics.h>
#include <kisBuilder/kisBuilder.h>
#include <kisEngine/kisWorld.h>
#include <kisRail/rail.h>

#include <unistd.h>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisEditor
{
    kisWorld* m_world;          // Running the railway game, as the game app does.
    kisTime m_lastFrameTime;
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

    // The game's world allocates with the App tag.
    KIS_MEM_SCOPE_BEGIN(kisMemTag::App);
    g_kisEditor->m_world = kisWorldCreate(kisRailGetGame());
    g_kisEditor->m_lastFrameTime = kisTimeNow();

    // World axes at the origin, one metre long, over the scene.
    g_kisEditor->m_gizmoMesh = kisGraphicsCreateAxisGizmoMesh();
    g_kisEditor->m_gizmoMaterial = kisGraphicsCreateVertexColorMaterial();
    g_kisEditor->m_gizmoInstance = kisGraphicsAddMeshInstance(g_kisEditor->m_gizmoMesh, g_kisEditor->m_gizmoMaterial, kisRenderLayer::Overlay);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEditorShutdown()
{
    kisGraphicsRemoveMeshInstance(g_kisEditor->m_gizmoInstance);
    kisGraphicsDestroyMaterial(g_kisEditor->m_gizmoMaterial);
    kisGraphicsDestroyMesh(g_kisEditor->m_gizmoMesh);

    kisWorldDestroy(g_kisEditor->m_world);
    KIS_MEM_SCOPE_END(kisMemTag::App);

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
    const kisTime now = kisTimeNow();
    const float dt = (float)kisTimeDelta(g_kisEditor->m_lastFrameTime, now);
    g_kisEditor->m_lastFrameTime = now;

    kisWorldUpdate(g_kisEditor->m_world, dt);
    kisGraphicsRender();
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEditorResize(unsigned int width, unsigned int height)
{
    kisGraphicsResize(width, height);
}


//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEditorSetContentScale(float contentScale)
{
    if(g_kisEditor != nullptr)
    {
        kisWorldSetContentScale(*g_kisEditor->m_world, contentScale);
    }
}
