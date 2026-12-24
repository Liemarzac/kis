#pragma once

#include "kisGraphicsShared.h"

#include <kisCore/kisFixedArray.h>
#include <kisCore/kisCore.h>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisMaterial
{
    kisMaterialType m_type;
    kisTextureHandle m_textureHandle;   // Textured and Emissive only.
    float m_intensity;                  // Emissive only.
    bool m_bActive;
};

//--------------------------------------------------------------------------
// Everything to draw: the instances (inactive ones are skipped) and the materials they refer to.
//--------------------------------------------------------------------------
struct kisRenderParams
{
    const kisMeshInstance* m_instances;
    uint32_t m_nInstances;
    const kisMaterial* m_materials;
    kisMatrix4 m_view;
    float m_fovY;       // Vertical field of view, radians.
    float m_nearZ;
    float m_farZ;
};

const uint32_t kisMaxNumMeshInstances = 1024;
typedef kisFixedArray<kisMeshInstance, kisMaxNumMeshInstances> kisMeshInstanceArray;
extern kisMeshInstanceArray g_kisMeshInstances;

const uint32_t kisMaxNumMaterials = 1024;
typedef kisFixedArray<kisMaterial, kisMaxNumMaterials> kisMaterialArray;
extern kisMaterialArray g_kisMaterials;


//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
size_t kisGraphicsImageSize2D(uint32_t width, uint32_t height, kisTextureFormat format);
