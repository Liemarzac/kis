#pragma once

#include "kisGraphicsShared.h"

#include <kisCore/kisCore.h>
#include <kisCore/kisArray.h>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisDDSFileInfo
{
    uint32_t m_width;
    uint32_t m_height;
    uint32_t m_pitch;
    uint32_t m_depth;
    uint32_t m_mipMapCount;
    uint32_t m_dataOffset;
    kisTextureFormat m_format;
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisGraphicsInit(const void* metalLayer);
void kisGraphicsShutdown();

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisGraphicsRender();
void kisGraphicsResize(uint32_t width, uint32_t height);

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisMeshHandle kisGraphicsCreateMesh(kisVertex_XYZ_UV_Color_Normal_Tangent_Bitangent* vertices, uint32_t nVertices, void* indices, uint32_t nIndices, kisIndexBufferType indexType);
void kisGraphicsDestroyMesh(kisMeshHandle meshHandle);

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisTextureHandle kisGraphicsCreateTexture2D(const void* data, size_t size, uint32_t width, uint32_t height, uint32_t mipLevels, const uint64_t* mipOffsets, kisTextureFormat format);
void kisGraphicsDestroyTexture(kisTextureHandle textureHandle);

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisMeshInstanceHandle kisGraphicsAddMeshInstance(kisMeshHandle meshHandle);

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisMeshInstance& kisGraphicsGetMeshInstance(kisMeshInstanceHandle meshInstanceHandle);

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisGraphicsGetDDSFileInfo(void* ddsData, size_t size, kisDDSFileInfo& info_out);

//--------------------------------------------------------------------------
// Loads a built .ktex texture, path relative to the data folder. Returns false, and logs why, if the
// file is missing or invalid, or the GPU cannot sample its format.
//--------------------------------------------------------------------------
bool kisGraphicsLoadTexture(const char* path, kisTextureHandle& handle_out);

//--------------------------------------------------------------------------
// What kisGraphicsLoadModel creates from one .kmesh file: a mesh and an instance per submesh, and
// the submeshes' diffuse textures.
//--------------------------------------------------------------------------
struct kisModel
{
    kisArray<kisMeshHandle> m_meshHandles;
    kisArray<kisMeshInstanceHandle> m_meshInstanceHandles;
    kisArray<kisTextureHandle> m_textureHandles;
};

//--------------------------------------------------------------------------
// Loads a built .kmesh file, path relative to the data folder, into model_out. Returns false, and
// logs why, if the file is missing or not a valid .kmesh; model_out is then left empty.
//--------------------------------------------------------------------------
bool kisGraphicsLoadModel(const char* path, kisModel& model_out);

//--------------------------------------------------------------------------
// Destroys the model's meshes and textures and empties it.
//--------------------------------------------------------------------------
void kisGraphicsDestroyModel(kisModel& model);

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisGraphicsSetModelOrientation(kisModel& model, const kisMatrix4& orientation);

//--------------------------------------------------------------------------
// Draws the X, Y and Z axes of transform as red, green and blue arrows of the given length, over
// the scene. Applies to the next kisGraphicsRender only: call it every frame.
//--------------------------------------------------------------------------
void kisGraphicsDrawAxisGizmo(const kisMatrix4& transform, float length);


