#pragma once

#include <kisCore/kisCore.h>
#include <kisCore/kisMath.h>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
enum class kisTextureFormat
{
    BC1_RGB,
    BC1_RGBA,
    BC2,
    BC3,
    BC4,
    BC5,
    BC6,
    BC7,
    R8G8B8A8,
    ASTC_4x4,
    ASTC_6x6,
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisMeshHandle
{
    uint32_t m_index;
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisMeshInstanceHandle
{
    uint32_t m_index;
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisTextureHandle
{
    uint32_t m_index;
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisMaterialHandle
{
    uint32_t m_index;
};

//--------------------------------------------------------------------------
// How a material shades its mesh. Each type is one pipeline.
//--------------------------------------------------------------------------
enum class kisMaterialType : uint32_t
{
    Textured,       // The material's texture, sampled with the mesh's UVs.
    VertexColor,    // The mesh's vertex colors, with light fixed shading. No texture.
    Emissive,       // The material's texture times its intensity, unlit: lamps and other light sources.
    Count
};

//--------------------------------------------------------------------------
// Draw order. Each layer is drawn after the previous one and over it: depth is cleared between
// layers, so instances only hide each other within a layer.
//--------------------------------------------------------------------------
enum class kisRenderLayer : uint32_t
{
    Scene,
    Overlay,        // Gizmos and other editing aids, always visible.
    Screen,         // The user interface, over everything. In pixels of the view from its top left, Y down,
                    // not seen through the camera: an instance's orientation places its mesh in pixels.
                    // Z is depth within the layer, from 0 (nearest) to 1.
    Count
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisMeshInstance
{
    kisMeshHandle m_meshHandle;
    kisMaterialHandle m_materialHandle;
    kisRenderLayer m_layer;
    bool m_bActive;                 // False once removed: its slot is reused by the next instance added.
    kisMatrix4 m_orientation;
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisVertex_XYZ_UV_Color_Normal_Tangent_Bitangent
{
    float m_position[3];
    float m_uv[2];
    float m_color[3];
    float m_normal[3];
    float m_tangent[3];
    float m_bitangent[3];
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
enum class kisIndexBufferType
{
    U16,
    U32
};
