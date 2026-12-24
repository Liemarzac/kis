#include "UnitCpp/UnitCpp.h"
#include <kisCore/kisArray.h>
#include <kisCore/kisMeshFile.h>

#include <string.h>

static const uint32_t k_testStride = 3 * sizeof(float);

//--------------------------------------------------------------------------
// A valid .kmesh with one triangle: 3 vertices of 3 floats, 3 16-bit indices.
//--------------------------------------------------------------------------
static void makeTriangleMeshFile(kisArray<uint8_t>& file)
{
    const size_t vertexOffset = 336;                                    // Header and table end at 328: aligned up to 16.
    const size_t indexOffset = vertexOffset + 48;                       // 36 bytes of vertices, padded to 48.
    file.resize(indexOffset + 3 * sizeof(uint16_t));

    kisMeshFileHeader header = { k_kisMeshFileMagic, k_kisMeshFileVersion, 1, k_testStride };
    memcpy(file.dataPointer(), &header, sizeof(header));

    kisMeshFileSubmesh submesh;
    memset(&submesh, 0, sizeof(submesh));
    submesh.m_vertexOffset = vertexOffset;
    submesh.m_indexOffset = indexOffset;
    submesh.m_nVertices = 3;
    submesh.m_nIndices = 3;
    submesh.m_indexType = kisMeshFileIndexType::U16;
    strcpy(submesh.m_diffuseTexture, "editor/texture.dds");
    memcpy(file.dataPointer() + sizeof(header), &submesh, sizeof(submesh));

    const float vertices[9] = { 0, 0, 0, 1, 0, 0, 0, 1, 0 };
    memcpy(file.dataPointer() + vertexOffset, vertices, sizeof(vertices));
    const uint16_t indices[3] = { 0, 1, 2 };
    memcpy(file.dataPointer() + indexOffset, indices, sizeof(indices));
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static kisMeshFileSubmesh& submeshOf(kisArray<uint8_t>& file)
{
    return *(kisMeshFileSubmesh*)(file.dataPointer() + sizeof(kisMeshFileHeader));
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
TEST(MeshFile, ParsesValidFile)
{
    kisArray<uint8_t> file;
    makeTriangleMeshFile(file);
    kisMeshFileView view;

    const bool bParsed = kisMeshFileParse(file.dataPointer(), file.num(), k_testStride, view);
    TEST_TRUE(bParsed);
    if(!bParsed)
    {
        return;     // UnitCpp keeps going after a failed check: don't read through an empty view.
    }

    TEST_EQUAL(view.m_header->m_nSubmeshes, 1u);
    TEST_EQUAL(view.m_submeshes[0].m_nIndices, 3u);
    TEST_EQUAL(((const float*)view.vertices(0))[3], 1.0f);
    TEST_EQUAL(((const uint16_t*)view.indices(0))[2], (uint16_t)2);
    TEST_EQUAL(strcmp(view.m_submeshes[0].m_diffuseTexture, "editor/texture.dds"), 0);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
TEST(MeshFile, RejectsBadHeader)
{
    kisMeshFileView view;

    kisArray<uint8_t> badMagic;
    makeTriangleMeshFile(badMagic);
    badMagic[0] = 'X';
    TEST_FALSE(kisMeshFileParse(badMagic.dataPointer(), badMagic.num(), k_testStride, view));

    kisArray<uint8_t> badVersion;
    makeTriangleMeshFile(badVersion);
    ((kisMeshFileHeader*)badVersion.dataPointer())->m_version = k_kisMeshFileVersion + 1;
    TEST_FALSE(kisMeshFileParse(badVersion.dataPointer(), badVersion.num(), k_testStride, view));

    kisArray<uint8_t> file;
    makeTriangleMeshFile(file);
    TEST_FALSE(kisMeshFileParse(file.dataPointer(), file.num(), k_testStride + 4, view));
    TEST_FALSE(kisMeshFileParse(file.dataPointer(), 8, k_testStride, view));
    TEST_FALSE(kisMeshFileParse(nullptr, 0, k_testStride, view));
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
TEST(MeshFile, RejectsOutOfBoundsData)
{
    kisMeshFileView view;

    kisArray<uint8_t> truncated;
    makeTriangleMeshFile(truncated);
    truncated.resize(truncated.num() - 1);
    TEST_FALSE(kisMeshFileParse(truncated.dataPointer(), truncated.num(), k_testStride, view));

    kisArray<uint8_t> tooManyVertices;
    makeTriangleMeshFile(tooManyVertices);
    submeshOf(tooManyVertices).m_nVertices = 0x40000000;
    TEST_FALSE(kisMeshFileParse(tooManyVertices.dataPointer(), tooManyVertices.num(), k_testStride, view));

    kisArray<uint8_t> hugeOffset;
    makeTriangleMeshFile(hugeOffset);
    submeshOf(hugeOffset).m_indexOffset = ~0ull & ~15ull;
    TEST_FALSE(kisMeshFileParse(hugeOffset.dataPointer(), hugeOffset.num(), k_testStride, view));

    kisArray<uint8_t> misaligned;
    makeTriangleMeshFile(misaligned);
    submeshOf(misaligned).m_vertexOffset += 4;
    TEST_FALSE(kisMeshFileParse(misaligned.dataPointer(), misaligned.num(), k_testStride, view));

    kisArray<uint8_t> tooManySubmeshes;
    makeTriangleMeshFile(tooManySubmeshes);
    ((kisMeshFileHeader*)tooManySubmeshes.dataPointer())->m_nSubmeshes = 2;
    TEST_FALSE(kisMeshFileParse(tooManySubmeshes.dataPointer(), tooManySubmeshes.num(), k_testStride, view));
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
TEST(MeshFile, RejectsBadSubmeshFields)
{
    kisMeshFileView view;

    kisArray<uint8_t> badIndexType;
    makeTriangleMeshFile(badIndexType);
    submeshOf(badIndexType).m_indexType = (kisMeshFileIndexType)7;
    TEST_FALSE(kisMeshFileParse(badIndexType.dataPointer(), badIndexType.num(), k_testStride, view));

    kisArray<uint8_t> unterminatedPath;
    makeTriangleMeshFile(unterminatedPath);
    memset(submeshOf(unterminatedPath).m_diffuseTexture, 'a', k_kisCoreMaxPathSize);
    TEST_FALSE(kisMeshFileParse(unterminatedPath.dataPointer(), unterminatedPath.num(), k_testStride, view));
}
