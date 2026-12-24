#include "kisMeshFile.h"

#include <cstring>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
size_t kisMeshFileIndexSize(kisMeshFileIndexType indexType)
{
    return indexType == kisMeshFileIndexType::U16 ? sizeof(uint16_t) : sizeof(uint32_t);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static bool kisMeshFileRangeIsValid(uint64_t offset, uint64_t size, size_t fileSize)
{
    return offset <= fileSize && size <= fileSize - offset && (offset % k_kisMeshFileDataAlignment) == 0;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisMeshFileParse(const void* data, size_t size, uint32_t expectedVertexStride, kisMeshFileView& view_out)
{
    view_out = kisMeshFileView();

    if(data == nullptr || size < sizeof(kisMeshFileHeader))
    {
        kisLogError("kmesh: file too small (%zu bytes)", size);
        return false;
    }

    const uint8_t* bytes = (const uint8_t*)data;
    const kisMeshFileHeader* header = (const kisMeshFileHeader*)bytes;

    if(header->m_magic != k_kisMeshFileMagic)
    {
        kisLogError("kmesh: bad magic");
        return false;
    }

    if(header->m_version != k_kisMeshFileVersion)
    {
        kisLogError("kmesh: version %u, expected %u: rebuild the data", header->m_version, k_kisMeshFileVersion);
        return false;
    }

    if(header->m_vertexStride != expectedVertexStride)
    {
        kisLogError("kmesh: vertex stride %u, expected %u", header->m_vertexStride, expectedVertexStride);
        return false;
    }

    const uint64_t submeshTableSize = (uint64_t)header->m_nSubmeshes * sizeof(kisMeshFileSubmesh);
    if(submeshTableSize > size - sizeof(kisMeshFileHeader))
    {
        kisLogError("kmesh: submesh table truncated");
        return false;
    }

    const kisMeshFileSubmesh* submeshes = (const kisMeshFileSubmesh*)(bytes + sizeof(kisMeshFileHeader));

    for(uint32_t i = 0; i < header->m_nSubmeshes; ++i)
    {
        const kisMeshFileSubmesh& submesh = submeshes[i];

        if(submesh.m_indexType != kisMeshFileIndexType::U16 && submesh.m_indexType != kisMeshFileIndexType::U32)
        {
            kisLogError("kmesh: submesh %u has an unknown index type", i);
            return false;
        }

        const uint64_t vertexSize = (uint64_t)submesh.m_nVertices * header->m_vertexStride;
        const uint64_t indexSize = (uint64_t)submesh.m_nIndices * kisMeshFileIndexSize(submesh.m_indexType);

        if(!kisMeshFileRangeIsValid(submesh.m_vertexOffset, vertexSize, size) ||
           !kisMeshFileRangeIsValid(submesh.m_indexOffset, indexSize, size))
        {
            kisLogError("kmesh: submesh %u data is out of bounds or misaligned", i);
            return false;
        }

        if(memchr(submesh.m_diffuseTexture, '\0', sizeof(submesh.m_diffuseTexture)) == nullptr)
        {
            kisLogError("kmesh: submesh %u texture path is not terminated", i);
            return false;
        }
    }

    view_out.m_header = header;
    view_out.m_submeshes = submeshes;
    view_out.m_data = bytes;
    return true;
}
