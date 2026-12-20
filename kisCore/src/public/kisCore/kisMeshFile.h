#pragma once

#include "kisCoreShared.h"

// .kmesh: meshes built by kisBuilder for the runtime.
//
// Little-endian. All offsets are in bytes from the start of the file.
//
//   kisMeshFileHeader
//   kisMeshFileSubmesh[m_nSubmeshes]
//   vertex and index data of each submesh, every block 16-byte aligned
//
// Bump k_kisMeshFileVersion whenever the layout changes; kisBuilder hashes it into the build key,
// so every .kmesh is rebuilt and old files are rejected by kisMeshFileParse.

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
constexpr uint32_t k_kisMeshFileMagic = 'K' | ('M' << 8) | ('S' << 16) | ('H' << 24);
constexpr uint32_t k_kisMeshFileVersion = 1;
constexpr uint32_t k_kisMeshFileDataAlignment = 16;

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
enum class kisMeshFileIndexType : uint32_t
{
    U16 = 0,
    U32 = 1,
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisMeshFileHeader
{
    uint32_t m_magic;
    uint32_t m_version;
    uint32_t m_nSubmeshes;
    uint32_t m_vertexStride;
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisMeshFileSubmesh
{
    uint64_t m_vertexOffset;
    uint64_t m_indexOffset;
    uint32_t m_nVertices;
    uint32_t m_nIndices;
    kisMeshFileIndexType m_indexType;
    float m_aabbMin[3];
    float m_aabbMax[3];

    // Diffuse texture, relative to the data folder. Empty when the submesh has none.
    char m_diffuseTexture[k_kisCoreMaxPathSize];
};

static_assert(sizeof(kisMeshFileHeader) == 16, ".kmesh header layout changed: bump k_kisMeshFileVersion");
static_assert(sizeof(kisMeshFileSubmesh) == 312, ".kmesh submesh layout changed: bump k_kisMeshFileVersion");

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisMeshFileView
{
    const kisMeshFileHeader* m_header = nullptr;
    const kisMeshFileSubmesh* m_submeshes = nullptr;
    const uint8_t* m_data = nullptr;

    const void* vertices(uint32_t iSubmesh) const { return m_data + m_submeshes[iSubmesh].m_vertexOffset; }
    const void* indices(uint32_t iSubmesh) const { return m_data + m_submeshes[iSubmesh].m_indexOffset; }
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
size_t kisMeshFileIndexSize(kisMeshFileIndexType indexType);

//--------------------------------------------------------------------------
// Validates a .kmesh file held in memory and returns a view on it. Nothing is copied: the data
// must outlive the view. Returns false, and logs why, if the file is not a valid .kmesh of the
// current version or its vertex stride is not expectedVertexStride.
//--------------------------------------------------------------------------
bool kisMeshFileParse(const void* data, size_t size, uint32_t expectedVertexStride, kisMeshFileView& view_out);
