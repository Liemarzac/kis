#include "kisGraphics.h"
#include "kisGraphicsShared.h"
#include "kisGraphicsPrivate.h"

#include "kisVk/kisVk.h"

#include "kisMem.h"

#include <kisCore/kisFile.h>
#include <kisCore/kisMeshFile.h>
#include <kisCore/kisTextureFile.h>

#include <math.h>
#include <string.h>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisMeshInstanceArray g_kisMeshInstances;
kisMaterialArray g_kisMaterials;

//--------------------------------------------------------------------------
// The camera given to kisGraphicsSetCamera.
//--------------------------------------------------------------------------
struct kisGraphicsCamera
{
    kisMatrix4 m_view = glm::lookAt(kisVec3(0.0f, 1.0f, 1.0f), kisVec3(0.0f, 0.0f, 0.0f), kisVec3(0.0f, 0.0f, 1.0f));
    float m_fovY = kisDegToRad(45.0f);
    float m_nearZ = 0.1f;
    float m_farZ = 10.0f;
};

static kisGraphicsCamera g_kisCamera;

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static const uint32_t k_kisGraphicsGizmoSegments = 16;          // Around each arrow.
static const float k_kisGraphicsGizmoShaftRadius = 0.02f;       // Relative to the arrow's length.
static const float k_kisGraphicsGizmoHeadRadius = 0.06f;
static const float k_kisGraphicsGizmoHeadLength = 0.2f;

//--------------------------------------------------------------------------
// Appends a vertex of the gizmo mesh. Arrows are built along +Z then rotated onto their axis by
// cycling the coordinates, which keeps the triangles' winding.
//--------------------------------------------------------------------------
static void kisGraphicsAddGizmoVertex(kisArray<kisVertex_XYZ_UV_Color_Normal_Tangent_Bitangent>& vertices, uint32_t axis,
                                      const kisVec3& position, const kisVec3& normal)
{
    kisVertex_XYZ_UV_Color_Normal_Tangent_Bitangent& vertex = vertices.add();
    for(uint32_t i = 0; i < 3; ++i)
    {
        // Axis 2 (Z) is the identity, axis 0 maps local Z to X, axis 1 maps local Z to Y.
        const uint32_t iSource = (i + 2 - axis) % 3;
        vertex.m_position[i] = position[iSource];
        vertex.m_normal[i] = normal[iSource];
        vertex.m_color[i] = (i == axis) ? 1.0f : 0.0f;
    }
}

//--------------------------------------------------------------------------
// Appends a ring of k_kisGraphicsGizmoSegments vertices around local Z and returns the first one's index.
//--------------------------------------------------------------------------
static uint32_t kisGraphicsAddGizmoRing(kisArray<kisVertex_XYZ_UV_Color_Normal_Tangent_Bitangent>& vertices, uint32_t axis,
                                        float z, float radius, float normalZ, bool bRadialNormal)
{
    const uint32_t iFirst = vertices.num();
    for(uint32_t i = 0; i < k_kisGraphicsGizmoSegments; ++i)
    {
        const float angle = 2.0f * glm::pi<float>() * (float)i / (float)k_kisGraphicsGizmoSegments;
        const kisVec3 radial(cosf(angle), sinf(angle), 0.0f);
        const kisVec3 normal = bRadialNormal ? glm::normalize(radial + kisVec3(0.0f, 0.0f, normalZ)) : kisVec3(0.0f, 0.0f, normalZ);
        kisGraphicsAddGizmoVertex(vertices, axis, kisVec3(radial.x * radius, radial.y * radius, z), normal);
    }
    return iFirst;
}

//--------------------------------------------------------------------------
// Triangles joining two rings, ring1 above ring0 along local Z, facing outwards.
//--------------------------------------------------------------------------
static void kisGraphicsAddGizmoBand(kisArray<uint16_t>& indices, uint32_t ring0, uint32_t ring1)
{
    for(uint32_t i = 0; i < k_kisGraphicsGizmoSegments; ++i)
    {
        const uint32_t j = (i + 1) % k_kisGraphicsGizmoSegments;
        const uint16_t quad[] = {(uint16_t)(ring0 + i), (uint16_t)(ring0 + j), (uint16_t)(ring1 + j),
                                 (uint16_t)(ring0 + i), (uint16_t)(ring1 + j), (uint16_t)(ring1 + i)};
        indices.add(quad, KIS_ARRAY_COUNT(quad));
    }
}

//--------------------------------------------------------------------------
// A disc closing a ring, facing down local Z.
//--------------------------------------------------------------------------
static void kisGraphicsAddGizmoCap(kisArray<kisVertex_XYZ_UV_Color_Normal_Tangent_Bitangent>& vertices, kisArray<uint16_t>& indices,
                                   uint32_t axis, float z, float radius)
{
    const uint32_t ring = kisGraphicsAddGizmoRing(vertices, axis, z, radius, -1.0f, false);
    const uint32_t center = vertices.num();
    kisGraphicsAddGizmoVertex(vertices, axis, kisVec3(0.0f, 0.0f, z), kisVec3(0.0f, 0.0f, -1.0f));

    for(uint32_t i = 0; i < k_kisGraphicsGizmoSegments; ++i)
    {
        const uint32_t j = (i + 1) % k_kisGraphicsGizmoSegments;
        const uint16_t triangle[] = {(uint16_t)center, (uint16_t)(ring + j), (uint16_t)(ring + i)};
        indices.add(triangle, KIS_ARRAY_COUNT(triangle));
    }
}

//--------------------------------------------------------------------------
// Each arrow is a capped cylinder and a cone.
//--------------------------------------------------------------------------
kisMeshHandle kisGraphicsCreateAxisGizmoMesh()
{
    kisArray<kisVertex_XYZ_UV_Color_Normal_Tangent_Bitangent> vertices;
    kisArray<uint16_t> indices;

    const float shaftLength = 1.0f - k_kisGraphicsGizmoHeadLength;
    // The cone's side normals lean towards the tip by its slope.
    const float headNormalZ = k_kisGraphicsGizmoHeadRadius / k_kisGraphicsGizmoHeadLength;

    for(uint32_t axis = 0; axis < 3; ++axis)
    {
        // Shaft.
        kisGraphicsAddGizmoCap(vertices, indices, axis, 0.0f, k_kisGraphicsGizmoShaftRadius);
        const uint32_t shaftBottom = kisGraphicsAddGizmoRing(vertices, axis, 0.0f, k_kisGraphicsGizmoShaftRadius, 0.0f, true);
        const uint32_t shaftTop = kisGraphicsAddGizmoRing(vertices, axis, shaftLength, k_kisGraphicsGizmoShaftRadius, 0.0f, true);
        kisGraphicsAddGizmoBand(indices, shaftBottom, shaftTop);

        // Head: the tip is a ring of zero radius, so each side triangle gets its own normal there.
        kisGraphicsAddGizmoCap(vertices, indices, axis, shaftLength, k_kisGraphicsGizmoHeadRadius);
        const uint32_t headBase = kisGraphicsAddGizmoRing(vertices, axis, shaftLength, k_kisGraphicsGizmoHeadRadius, headNormalZ, true);
        const uint32_t headTip = kisGraphicsAddGizmoRing(vertices, axis, 1.0f, 0.0f, headNormalZ, true);
        kisGraphicsAddGizmoBand(indices, headBase, headTip);
    }

    KIS_ASSERT(vertices.num() <= UINT16_MAX);
    kisMeshHandle handle = kisGraphicsCreateMesh(vertices.dataPointer(), vertices.num(), indices.dataPointer(), indices.num(), kisIndexBufferType::U16);

    vertices.deallocate();
    indices.deallocate();
    return handle;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisGraphicsInit(const void* metalLayer)
{
    kisVkInit(metalLayer);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisGraphicsShutdown()
{
    kisVkShutdown();
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisGraphicsSetCamera(const kisMatrix4& view, float fovY, float nearZ, float farZ)
{
    g_kisCamera.m_view = view;
    g_kisCamera.m_fovY = fovY;
    g_kisCamera.m_nearZ = nearZ;
    g_kisCamera.m_farZ = farZ;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisGraphicsRender()
{
    kisRenderParams renderParams;
    renderParams.m_instances = g_kisMeshInstances.dataPointer();
    renderParams.m_nInstances = g_kisMeshInstances.num();
    renderParams.m_materials = g_kisMaterials.dataPointer();
    renderParams.m_view = g_kisCamera.m_view;
    renderParams.m_fovY = g_kisCamera.m_fovY;
    renderParams.m_nearZ = g_kisCamera.m_nearZ;
    renderParams.m_farZ = g_kisCamera.m_farZ;
    kisVkRender(renderParams);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisGraphicsResize(uint32_t width, uint32_t height)
{
    kisVkResize(width, height);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisGraphicsGetViewSize(uint32_t& width_out, uint32_t& height_out)
{
    kisVkGetViewSize(width_out, height_out);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisMeshHandle kisGraphicsCreateMesh(kisVertex_XYZ_UV_Color_Normal_Tangent_Bitangent* vertices, uint32_t nVertices, void* indices, uint32_t nIndices, kisIndexBufferType indexType)
{
    kisMeshHandle handle = {
        .m_index = kisVkCreateMesh(vertices, nVertices, indices, nIndices, indexType)
    };

    return handle;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisGraphicsDestroyMesh(kisMeshHandle handle)
{
    kisVkDestroyMesh(handle.m_index);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisTextureHandle kisGraphicsCreateTexture2D(const void* data, size_t size, uint32_t width, uint32_t height, uint32_t mipLevels, const uint64_t* mipOffsets, kisTextureFormat format)
{
    kisTextureHandle handle = {
        .m_index = kisVkCreateTexture2D(data, size, width, height, mipLevels, mipOffsets, format)
    };

    return handle;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisGraphicsDestroyTexture(kisTextureHandle textureHandle)
{
    kisVkDestroyTexture2D(textureHandle.m_index);
}

//--------------------------------------------------------------------------
// The first removed slot, or a new one: handles stay valid while other elements come and go.
//--------------------------------------------------------------------------
template<typename T, size_t N>
static uint32_t kisGraphicsAllocateSlot(kisFixedArray<T, N>& elements)
{
    for(uint32_t i = 0; i < elements.num(); ++i)
    {
        if(!elements[i].m_bActive)
        {
            return i;
        }
    }

    KIS_LOG_ASSERT(elements.num() < N, "Out of slots (%zu)", N);
    elements.add();
    return elements.num() - 1;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static kisMaterialHandle kisGraphicsCreateMaterial(kisMaterialType type, kisTextureHandle textureHandle, float intensity = 1.0f)
{
    const uint32_t index = kisGraphicsAllocateSlot(g_kisMaterials);
    kisMaterial& material = g_kisMaterials[index];
    material.m_type = type;
    material.m_textureHandle = textureHandle;
    material.m_intensity = intensity;
    material.m_bActive = true;
    return kisMaterialHandle{.m_index = index};
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisMaterialHandle kisGraphicsCreateTexturedMaterial(kisTextureHandle textureHandle)
{
    return kisGraphicsCreateMaterial(kisMaterialType::Textured, textureHandle);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisMaterialHandle kisGraphicsCreateVertexColorMaterial()
{
    return kisGraphicsCreateMaterial(kisMaterialType::VertexColor, kisTextureHandle{.m_index = 0});
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisMaterialHandle kisGraphicsCreateEmissiveMaterial(kisTextureHandle textureHandle, float intensity)
{
    return kisGraphicsCreateMaterial(kisMaterialType::Emissive, textureHandle, intensity);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisTextureHandle kisGraphicsGetMaterialTexture(kisMaterialHandle handle)
{
    const kisMaterial& material = g_kisMaterials[handle.m_index];
    KIS_ASSERT(material.m_bActive && material.m_type != kisMaterialType::VertexColor);
    return material.m_textureHandle;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisGraphicsDestroyMaterial(kisMaterialHandle handle)
{
    KIS_ASSERT(g_kisMaterials[handle.m_index].m_bActive);
    g_kisMaterials[handle.m_index].m_bActive = false;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisMeshInstanceHandle kisGraphicsAddMeshInstance(kisMeshHandle meshHandle, kisMaterialHandle materialHandle, kisRenderLayer layer)
{
    KIS_ASSERT(g_kisMaterials[materialHandle.m_index].m_bActive);

    const uint32_t index = kisGraphicsAllocateSlot(g_kisMeshInstances);
    kisMeshInstance& instance = g_kisMeshInstances[index];
    instance.m_meshHandle = meshHandle;
    instance.m_materialHandle = materialHandle;
    instance.m_layer = layer;
    instance.m_bActive = true;
    instance.m_orientation = kisMatrix4(1.0f);
    return kisMeshInstanceHandle{.m_index = index};
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisGraphicsRemoveMeshInstance(kisMeshInstanceHandle handle)
{
    KIS_ASSERT(g_kisMeshInstances[handle.m_index].m_bActive);
    g_kisMeshInstances[handle.m_index].m_bActive = false;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisMeshInstance& kisGraphicsGetMeshInstance(kisMeshInstanceHandle handle)
{
    return g_kisMeshInstances[handle.m_index];
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
size_t kisGraphicsImageSize2D(uint32_t width, uint32_t height, kisTextureFormat format)
{
    switch (format)
    {
        case kisTextureFormat::R8G8B8A8:
            return width * height * 4;

        case kisTextureFormat::BC1_RGB:
        case kisTextureFormat::BC1_RGBA:
        case kisTextureFormat::BC4:
            return width * height / 2;

        case kisTextureFormat::BC2:
        case kisTextureFormat::BC3:
        case kisTextureFormat::BC5:
        case kisTextureFormat::BC6:
        case kisTextureFormat::BC7:
            return width * height;

        default:
            KIS_LOG_ASSERT(false, "Unsupported image format");
            return 0;
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisGraphicsGetDDSFileInfo(void* ddsData, size_t size, kisDDSFileInfo& info_out)
{
    enum DDPF
    {
        DDPF_ALPHAPIXELS = 0x1,
        DDPF_ALPHA = 0x2,
        DDPF_FOURCC = 0x4,
        DDPF_RGB = 0x40,
        DDPF_YUV = 0x200,
        DDPF_LUMINANCE = 0x20000
    };

    enum DXGI_FORMAT
    {
        DXGI_FORMAT_UNKNOWN = 0,
        DXGI_FORMAT_R32G32B32A32_TYPELESS = 1,
        DXGI_FORMAT_R32G32B32A32_FLOAT = 2,
        DXGI_FORMAT_R32G32B32A32_UINT = 3,
        DXGI_FORMAT_R32G32B32A32_SINT = 4,
        DXGI_FORMAT_R32G32B32_TYPELESS = 5,
        DXGI_FORMAT_R32G32B32_FLOAT = 6,
        DXGI_FORMAT_R32G32B32_UINT = 7,
        DXGI_FORMAT_R32G32B32_SINT = 8,
        DXGI_FORMAT_R16G16B16A16_TYPELESS = 9,
        DXGI_FORMAT_R16G16B16A16_FLOAT = 10,
        DXGI_FORMAT_R16G16B16A16_UNORM = 11,
        DXGI_FORMAT_R16G16B16A16_UINT = 12,
        DXGI_FORMAT_R16G16B16A16_SNORM = 13,
        DXGI_FORMAT_R16G16B16A16_SINT = 14,
        DXGI_FORMAT_R32G32_TYPELESS = 15,
        DXGI_FORMAT_R32G32_FLOAT = 16,
        DXGI_FORMAT_R32G32_UINT = 17,
        DXGI_FORMAT_R32G32_SINT = 18,
        DXGI_FORMAT_R32G8X24_TYPELESS = 19,
        DXGI_FORMAT_D32_FLOAT_S8X24_UINT = 20,
        DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS = 21,
        DXGI_FORMAT_X32_TYPELESS_G8X24_UINT = 22,
        DXGI_FORMAT_R10G10B10A2_TYPELESS = 23,
        DXGI_FORMAT_R10G10B10A2_UNORM = 24,
        DXGI_FORMAT_R10G10B10A2_UINT = 25,
        DXGI_FORMAT_R11G11B10_FLOAT = 26,
        DXGI_FORMAT_R8G8B8A8_TYPELESS = 27,
        DXGI_FORMAT_R8G8B8A8_UNORM = 28,
        DXGI_FORMAT_R8G8B8A8_UNORM_SRGB = 29,
        DXGI_FORMAT_R8G8B8A8_UINT = 30,
        DXGI_FORMAT_R8G8B8A8_SNORM = 31,
        DXGI_FORMAT_R8G8B8A8_SINT = 32,
        DXGI_FORMAT_R16G16_TYPELESS = 33,
        DXGI_FORMAT_R16G16_FLOAT = 34,
        DXGI_FORMAT_R16G16_UNORM = 35,
        DXGI_FORMAT_R16G16_UINT = 36,
        DXGI_FORMAT_R16G16_SNORM = 37,
        DXGI_FORMAT_R16G16_SINT = 38,
        DXGI_FORMAT_R32_TYPELESS = 39,
        DXGI_FORMAT_D32_FLOAT = 40,
        DXGI_FORMAT_R32_FLOAT = 41,
        DXGI_FORMAT_R32_UINT = 42,
        DXGI_FORMAT_R32_SINT = 43,
        DXGI_FORMAT_R24G8_TYPELESS = 44,
        DXGI_FORMAT_D24_UNORM_S8_UINT = 45,
        DXGI_FORMAT_R24_UNORM_X8_TYPELESS = 46,
        DXGI_FORMAT_X24_TYPELESS_G8_UINT = 47,
        DXGI_FORMAT_R8G8_TYPELESS = 48,
        DXGI_FORMAT_R8G8_UNORM = 49,
        DXGI_FORMAT_R8G8_UINT = 50,
        DXGI_FORMAT_R8G8_SNORM = 51,
        DXGI_FORMAT_R8G8_SINT = 52,
        DXGI_FORMAT_R16_TYPELESS = 53,
        DXGI_FORMAT_R16_FLOAT = 54,
        DXGI_FORMAT_D16_UNORM = 55,
        DXGI_FORMAT_R16_UNORM = 56,
        DXGI_FORMAT_R16_UINT = 57,
        DXGI_FORMAT_R16_SNORM = 58,
        DXGI_FORMAT_R16_SINT = 59,
        DXGI_FORMAT_R8_TYPELESS = 60,
        DXGI_FORMAT_R8_UNORM = 61,
        DXGI_FORMAT_R8_UINT = 62,
        DXGI_FORMAT_R8_SNORM = 63,
        DXGI_FORMAT_R8_SINT = 64,
        DXGI_FORMAT_A8_UNORM = 65,
        DXGI_FORMAT_R1_UNORM = 66,
        DXGI_FORMAT_R9G9B9E5_SHAREDEXP = 67,
        DXGI_FORMAT_R8G8_B8G8_UNORM = 68,
        DXGI_FORMAT_G8R8_G8B8_UNORM = 69,
        DXGI_FORMAT_BC1_TYPELESS = 70,
        DXGI_FORMAT_BC1_UNORM = 71,
        DXGI_FORMAT_BC1_UNORM_SRGB = 72,
        DXGI_FORMAT_BC2_TYPELESS = 73,
        DXGI_FORMAT_BC2_UNORM = 74,
        DXGI_FORMAT_BC2_UNORM_SRGB = 75,
        DXGI_FORMAT_BC3_TYPELESS = 76,
        DXGI_FORMAT_BC3_UNORM = 77,
        DXGI_FORMAT_BC3_UNORM_SRGB = 78,
        DXGI_FORMAT_BC4_TYPELESS = 79,
        DXGI_FORMAT_BC4_UNORM = 80,
        DXGI_FORMAT_BC4_SNORM = 81,
        DXGI_FORMAT_BC5_TYPELESS = 82,
        DXGI_FORMAT_BC5_UNORM = 83,
        DXGI_FORMAT_BC5_SNORM = 84,
        DXGI_FORMAT_B5G6R5_UNORM = 85,
        DXGI_FORMAT_B5G5R5A1_UNORM = 86,
        DXGI_FORMAT_B8G8R8A8_UNORM = 87,
        DXGI_FORMAT_B8G8R8X8_UNORM = 88,
        DXGI_FORMAT_R10G10B10_XR_BIAS_A2_UNORM = 89,
        DXGI_FORMAT_B8G8R8A8_TYPELESS = 90,
        DXGI_FORMAT_B8G8R8A8_UNORM_SRGB = 91,
        DXGI_FORMAT_B8G8R8X8_TYPELESS = 92,
        DXGI_FORMAT_B8G8R8X8_UNORM_SRGB = 93,
        DXGI_FORMAT_BC6H_TYPELESS = 94,
        DXGI_FORMAT_BC6H_UF16 = 95,
        DXGI_FORMAT_BC6H_SF16 = 96,
        DXGI_FORMAT_BC7_TYPELESS = 97,
        DXGI_FORMAT_BC7_UNORM = 98,
        DXGI_FORMAT_BC7_UNORM_SRGB = 99,
        DXGI_FORMAT_AYUV = 100,
        DXGI_FORMAT_Y410 = 101,
        DXGI_FORMAT_Y416 = 102,
        DXGI_FORMAT_NV12 = 103,
        DXGI_FORMAT_P010 = 104,
        DXGI_FORMAT_P016 = 105,
        DXGI_FORMAT_420_OPAQUE = 106,
        DXGI_FORMAT_YUY2 = 107,
        DXGI_FORMAT_Y210 = 108,
        DXGI_FORMAT_Y216 = 109,
        DXGI_FORMAT_NV11 = 110,
        DXGI_FORMAT_AI44 = 111,
        DXGI_FORMAT_IA44 = 112,
        DXGI_FORMAT_P8 = 113,
        DXGI_FORMAT_A8P8 = 114,
        DXGI_FORMAT_B4G4R4A4_UNORM = 115,
        DXGI_FORMAT_P208 = 130,
        DXGI_FORMAT_V208 = 131,
        DXGI_FORMAT_V408 = 132,
        DXGI_FORMAT_SAMPLER_FEEDBACK_MIN_MIP_OPAQUE,
        DXGI_FORMAT_SAMPLER_FEEDBACK_MIP_REGION_USED_OPAQUE,
        DXGI_FORMAT_FORCE_UINT = 0xffffffff
    };

    enum D3D10_RESOURCE_DIMENSION
    {
        D3D10_RESOURCE_DIMENSION_UNKNOWN = 0,
        D3D10_RESOURCE_DIMENSION_BUFFER = 1,
        D3D10_RESOURCE_DIMENSION_TEXTURE1D = 2,
        D3D10_RESOURCE_DIMENSION_TEXTURE2D = 3,
        D3D10_RESOURCE_DIMENSION_TEXTURE3D = 4
    };

    struct DDS_PIXELFORMAT
    {
        uint32_t dwSize;
        uint32_t dwFlags;
        uint32_t dwFourCC;
        uint32_t dwRGBBitCount;
        uint32_t dwRBitMask;
        uint32_t dwGBitMask;
        uint32_t dwBBitMask;
        uint32_t dwABitMask;
    };

    struct DDS_HEADER
    {
        uint32_t           dwSize;
        uint32_t           dwFlags;
        uint32_t           dwHeight;
        uint32_t           dwWidth;
        uint32_t           dwPitchOrLinearSize;
        uint32_t           dwDepth;
        uint32_t           dwMipMapCount;
        uint32_t           dwReserved1[11];
        DDS_PIXELFORMAT    ddspf;
        uint32_t           dwCaps;
        uint32_t           dwCaps2;
        uint32_t           dwCaps3;
        uint32_t           dwCaps4;
        uint32_t           dwReserved2;
    } ddsHeader;

//    struct DDS_HEADER_DXT10
//    {
//        DXGI_FORMAT                     dxgiFormat;
//        D3D10_RESOURCE_DIMENSION        resourceDimension;
//        uint32_t                        miscFlag;
//        uint32_t                        arraySize;
//        uint32_t                        miscFlags2;
//    } ddsHeaderDXT10;

    const uint8_t* end = (uint8_t*)ddsData + size;

    uint8_t* p = (uint8_t*)ddsData;

    uint32_t magicNumber;
    if(p + sizeof(magicNumber) > end)
    {
        return false;
    }

    memcpy(&magicNumber, p, sizeof(magicNumber));

    if(magicNumber != 0x20534444)
    {
        // Incorrect tag.
        return false;
    }

    p += sizeof(magicNumber);

    if(p + sizeof(DDS_HEADER) > end)
    {
        return false;
    }

    memcpy(&ddsHeader, p, sizeof(ddsHeader));
    p += sizeof(ddsHeader);

    if((ddsHeader.ddspf.dwFlags & DDPF_FOURCC) != 0)
    {
        char fourCC[5];
        memcpy(fourCC, &ddsHeader.ddspf.dwFourCC, 4);
        fourCC[4] = '\0';

        #define MAKE_FOURCC(A, B, C, D) ((uint32_t)A << 24) | ((uint32_t)B << 16) | ((uint32_t)C << 8) | ((uint32_t)D);
        const uint32_t fourCCAsUint32 = MAKE_FOURCC(fourCC[0], fourCC[1], fourCC[2], fourCC[3]);
        //const uint32_t DX10 = MAKE_FOURCC('D', 'X', '1', '0');
        const uint32_t DXT1 = MAKE_FOURCC('D', 'X', 'T', '1');
        //const uint32_t DXT2 = MAKE_FOURCC('D', 'X', 'T', '2');
        const uint32_t DXT3 = MAKE_FOURCC('D', 'X', 'T', '3');
        //const uint32_t DXT4 = MAKE_FOURCC('D', 'X', 'T', '4');
        const uint32_t DXT5 = MAKE_FOURCC('D', 'X', 'T', '5');

        switch (fourCCAsUint32)
        {
            case DXT1:
                if((ddsHeader.ddspf.dwFlags & DDPF_ALPHA) != 0)
                {
                    info_out.m_format = kisTextureFormat::BC1_RGBA;
                }
                else
                {
                    info_out.m_format = kisTextureFormat::BC1_RGB;
                }
                break;

            case DXT3:
                info_out.m_format = kisTextureFormat::BC2;
                break;

            case DXT5:
                info_out.m_format = kisTextureFormat::BC3;
                break;
                
            default:
                return false;
        }

        info_out.m_dataOffset = (uint32_t)(p - (uint8_t*)ddsData);
        info_out.m_width = ddsHeader.dwWidth;
        info_out.m_height = ddsHeader.dwHeight;
        info_out.m_depth = ddsHeader.dwDepth;
        info_out.m_mipMapCount = ddsHeader.dwMipMapCount;
        info_out.m_pitch = ddsHeader.dwPitchOrLinearSize;
    }
    return true;
}


//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static kisTextureFormat kisGraphicsTextureFormat(kisTextureFileFormat format)
{
    switch(format)
    {
        case kisTextureFileFormat::BC1:         return kisTextureFormat::BC1_RGB;
        case kisTextureFileFormat::BC7:         return kisTextureFormat::BC7;
        case kisTextureFileFormat::ASTC_4x4:    return kisTextureFormat::ASTC_4x4;
        case kisTextureFileFormat::ASTC_6x6:    return kisTextureFormat::ASTC_6x6;
        default:
            KIS_LOG_ASSERT(false, "Unknown .ktex format");
            return kisTextureFormat::BC1_RGB;
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisGraphicsLoadTexture(const char* path, kisTextureHandle& handle_out)
{
    kisFileBuffer fileBuffer = kisFileBufferCreate(path);
    if(fileBuffer.m_data == nullptr)
    {
        kisLogError("Could not open texture %s", path);
        return false;
    }

    kisTextureFileView textureFile;
    bool bLoaded = kisTextureFileParse(fileBuffer.m_data, fileBuffer.m_size, textureFile);
    if(!bLoaded)
    {
        kisLogError("Could not load texture %s", path);
    }
    else
    {
        const kisTextureFormat format = kisGraphicsTextureFormat(textureFile.m_header->m_format);
        bLoaded = kisVkIsTextureFormatSupported(format);
        if(!bLoaded)
        {
            kisLogError("Texture %s: this GPU cannot sample its format (%u): was it built for this platform?", path, (uint32_t)textureFile.m_header->m_format);
        }
        else
        {
            const uint32_t nMips = textureFile.m_header->m_nMips;
            uint64_t mipOffsets[k_kisTextureFileMaxMips];
            for(uint32_t i = 0; i < nMips; ++i)
            {
                mipOffsets[i] = textureFile.m_mips[i].m_offset;
            }

            handle_out = kisGraphicsCreateTexture2D(fileBuffer.m_data, fileBuffer.m_size, textureFile.m_header->m_width, textureFile.m_header->m_height,
                                                    nMips, mipOffsets, format);
        }
    }

    kisFileBufferDestroy(fileBuffer);
    return bLoaded;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisGraphicsLoadModel(const char* path, kisModel& model_out)
{
    kisFileBuffer fileBuffer = kisFileBufferCreate(path);
    if(fileBuffer.m_data == nullptr)
    {
        kisLogError("Could not open mesh %s", path);
        return false;
    }

    kisMeshFileView meshFile;
    if(!kisMeshFileParse(fileBuffer.m_data, fileBuffer.m_size, sizeof(kisVertex_XYZ_UV_Color_Normal_Tangent_Bitangent), meshFile))
    {
        kisLogError("Could not load mesh %s", path);
        kisFileBufferDestroy(fileBuffer);
        return false;
    }

    for(uint32_t iSubmesh = 0; iSubmesh < meshFile.m_header->m_nSubmeshes; ++iSubmesh)
    {
        const kisMeshFileSubmesh& submesh = meshFile.m_submeshes[iSubmesh];

        kisTextureHandle textureHandle;
        kisMaterialHandle materialHandle;
        if(submesh.m_diffuseTexture[0] != '\0' && kisGraphicsLoadTexture(submesh.m_diffuseTexture, textureHandle))
        {
            model_out.m_textureHandles.add(textureHandle);
            materialHandle = kisGraphicsCreateTexturedMaterial(textureHandle);
        }
        else
        {
            materialHandle = kisGraphicsCreateVertexColorMaterial();
        }
        model_out.m_materialHandles.add(materialHandle);

        const kisIndexBufferType indexType = submesh.m_indexType == kisMeshFileIndexType::U16 ? kisIndexBufferType::U16 : kisIndexBufferType::U32;
        kisMeshHandle meshHandle = kisGraphicsCreateMesh((kisVertex_XYZ_UV_Color_Normal_Tangent_Bitangent*)meshFile.vertices(iSubmesh), submesh.m_nVertices,
                                                         (void*)meshFile.indices(iSubmesh), submesh.m_nIndices, indexType);
        model_out.m_meshHandles.add(meshHandle);
        model_out.m_meshInstanceHandles.add(kisGraphicsAddMeshInstance(meshHandle, materialHandle, kisRenderLayer::Scene));
    }

    kisFileBufferDestroy(fileBuffer);
    return true;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisGraphicsDestroyModel(kisModel& model)
{
    for(kisMeshInstanceHandle meshInstanceHandle : model.m_meshInstanceHandles)
    {
        kisGraphicsRemoveMeshInstance(meshInstanceHandle);
    }

    for(kisMaterialHandle materialHandle : model.m_materialHandles)
    {
        kisGraphicsDestroyMaterial(materialHandle);
    }

    for(kisMeshHandle meshHandle : model.m_meshHandles)
    {
        kisGraphicsDestroyMesh(meshHandle);
    }

    for(kisTextureHandle textureHandle : model.m_textureHandles)
    {
        kisGraphicsDestroyTexture(textureHandle);
    }

    model.m_meshHandles.deallocate();
    model.m_materialHandles.deallocate();
    model.m_meshInstanceHandles.deallocate();
    model.m_textureHandles.deallocate();
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisGraphicsSetModelOrientation(kisModel& model, const kisMatrix4& orientation)
{
    for(kisMeshInstanceHandle handle : model.m_meshInstanceHandles)
    {
        kisGraphicsGetMeshInstance(handle).m_orientation = orientation;
    }
}
