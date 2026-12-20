#include "kisEditor.h"

#include <kisCore/kisCore.h>
#include <kisCore/kisStringANSIStatic.h>
#include <kisCore/kisArray.h>
#include <kisCore/kisBuffer.h>
#include <kisCore/kisFile.h>
#include <kisCore/kisFixedArray.h>
#include <kisCore/kisTime.h>
#include <kisGraphics/kisGraphics.h>
#include <kisCore/kisMeshFile.h>
#include <kisBuilder/kisBuilder.h>

#include <unistd.h>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisEditor
{
    kisArray<kisMeshHandle> m_meshHandles;
    kisArray<kisMeshInstanceHandle> m_meshInstanceHandles;
    kisArray<kisTextureHandle> m_textureHandles;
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
void kisEditorLoadScene(const char* path)
{
    kisFileBuffer fileBuffer = kisFileBufferCreate(path);
    kisMeshFileView meshFile;
    if(!kisMeshFileParse(fileBuffer.m_data, fileBuffer.m_size, sizeof(kisVertex_XYZ_UV_Color_Normal_Tangent_Bitangent), meshFile))
    {
        KIS_LOG_ASSERT(false, "Could not load mesh %s", path);
        kisFileBufferDestroy(fileBuffer);
        return;
    }

    for(uint32_t iSubmesh = 0; iSubmesh < meshFile.m_header->m_nSubmeshes; ++iSubmesh)
    {
        const kisMeshFileSubmesh& submesh = meshFile.m_submeshes[iSubmesh];

        if(submesh.m_diffuseTexture[0] != '\0')
        {
            kisTextureHandle textureHandle;
            if(kisGraphicsLoadTextureDDS(submesh.m_diffuseTexture, textureHandle))
            {
                g_kisEditor->m_textureHandles.add(textureHandle);
            }
        }

        const kisIndexBufferType indexType = submesh.m_indexType == kisMeshFileIndexType::U16 ? kisIndexBufferType::U16 : kisIndexBufferType::U32;
        kisMeshHandle meshHandle = kisGraphicsCreateMesh((kisVertex_XYZ_UV_Color_Normal_Tangent_Bitangent*)meshFile.vertices(iSubmesh), submesh.m_nVertices,
                                                         (void*)meshFile.indices(iSubmesh), submesh.m_nIndices, indexType);
        g_kisEditor->m_meshHandles.add(meshHandle);

        kisMeshInstanceHandle meshInstanceHandle = kisGraphicsAddMeshInstance(meshHandle);
        g_kisEditor->m_meshInstanceHandles.add(meshInstanceHandle);
    }

    kisFileBufferDestroy(fileBuffer);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEditorUnloadScene()
{
    g_kisEditor->m_meshInstanceHandles.empty();

    for(kisMeshHandle meshHandle : g_kisEditor->m_meshHandles)
    {
        kisGraphicsDestroyMesh(meshHandle);
    }

    for(kisTextureHandle textureHandle : g_kisEditor->m_textureHandles)
    {
        kisGraphicsDestroyTexture(textureHandle);
    }

    g_kisEditor->m_meshHandles.empty();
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
    kisFilePathString path = "editor/plane.kmesh";
    kisEditorLoadScene(path.c_str());
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEditorShutdown()
{
    kisEditorUnloadScene();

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
    static kisTime startTime = kisTimeNow();
    const double elapsed = kisTimeDelta(startTime, kisTimeNow());
    const float zRot = kisDegToRad((float)(90.0 * elapsed));

    kisMatrix4 orientation = glm::rotate(kisMatrix4(1.0f), zRot, kisVec3(0.0f, 0.0f, 1.0f));

    for(kisMeshInstanceHandle handle : g_kisEditor->m_meshInstanceHandles)
    {
        kisMeshInstance& instance = kisGraphicsGetMeshInstance(handle);
        instance.m_orientation = orientation;
    }

    kisGraphicsRender();
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisEditorResize(unsigned int width, unsigned int height)
{
    kisGraphicsResize(width, height);
}

