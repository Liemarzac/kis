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
// The size of the image drawn each frame, in pixels: the window's.
//--------------------------------------------------------------------------
void kisGraphicsGetViewSize(uint32_t& width_out, uint32_t& height_out);

//--------------------------------------------------------------------------
// The camera every following frame is drawn from: its view matrix (world to camera) and a
// perspective projection with this vertical field of view, in radians. The aspect ratio is the
// window's. Until it is set, the camera is at (0, 1, 1) looking at the origin, Z up.
//--------------------------------------------------------------------------
void kisGraphicsSetCamera(const kisMatrix4& view, float fovY, float nearZ, float farZ);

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
kisMaterialHandle kisGraphicsCreateTexturedMaterial(kisTextureHandle textureHandle);
kisMaterialHandle kisGraphicsCreateVertexColorMaterial();
kisMaterialHandle kisGraphicsCreateEmissiveMaterial(kisTextureHandle textureHandle, float intensity);
kisTextureHandle kisGraphicsGetMaterialTexture(kisMaterialHandle materialHandle);    // Textured and Emissive only.
void kisGraphicsDestroyMaterial(kisMaterialHandle materialHandle);

//--------------------------------------------------------------------------
// Adds an instance of the mesh, drawn with the material in the layer every frame until it is
// removed. Its orientation starts as the identity.
//--------------------------------------------------------------------------
kisMeshInstanceHandle kisGraphicsAddMeshInstance(kisMeshHandle meshHandle, kisMaterialHandle materialHandle, kisRenderLayer layer);
void kisGraphicsRemoveMeshInstance(kisMeshInstanceHandle meshInstanceHandle);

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
// What kisGraphicsLoadModel creates from one .kmesh file: per submesh a mesh, a material (textured
// with its diffuse texture, or vertex colored if it has none) and an instance in the scene layer.
//--------------------------------------------------------------------------
struct kisModel
{
    kisArray<kisMeshHandle> m_meshHandles;
    kisArray<kisMaterialHandle> m_materialHandles;
    kisArray<kisMeshInstanceHandle> m_meshInstanceHandles;
    kisArray<kisTextureHandle> m_textureHandles;
};

//--------------------------------------------------------------------------
// Loads a built .kmesh file, path relative to the data folder, into model_out. Returns false, and
// logs why, if the file is missing or not a valid .kmesh; model_out is then left empty.
//--------------------------------------------------------------------------
bool kisGraphicsLoadModel(const char* path, kisModel& model_out);

//--------------------------------------------------------------------------
// Removes the model's instances, destroys its meshes, materials and textures, and empties it.
//--------------------------------------------------------------------------
void kisGraphicsDestroyModel(kisModel& model);

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisGraphicsSetModelOrientation(kisModel& model, const kisMatrix4& orientation);

//--------------------------------------------------------------------------
// A mesh of the X, Y and Z axes as red, green and blue arrows of length 1 from the origin. Draw it
// with a vertex color material, usually in the overlay layer, and scale it with its instance.
//--------------------------------------------------------------------------
kisMeshHandle kisGraphicsCreateAxisGizmoMesh();


