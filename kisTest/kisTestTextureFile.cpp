#include "UnitCpp/UnitCpp.h"
#include <kisCore/kisArray.h>
#include <kisCore/kisTextureFile.h>

#include <string.h>

//--------------------------------------------------------------------------
// A valid 8x8 BC1 .ktex with its full chain of 4 mips. Mip data bytes are the mip's index.
//--------------------------------------------------------------------------
static void makeTextureFile(kisArray<uint8_t>& file)
{
    const uint32_t nMips = 4;
    kisTextureFileHeader header = { k_kisTextureFileMagic, k_kisTextureFileVersion, kisTextureFileFormat::BC1, 8, 8, nMips, { 0, 0 } };

    kisTextureFileMip mips[nMips];
    uint64_t offset = sizeof(header) + sizeof(mips);
    for(uint32_t i = 0; i < nMips; ++i)
    {
        offset = (offset + k_kisTextureFileDataAlignment - 1) & ~(uint64_t)(k_kisTextureFileDataAlignment - 1);
        mips[i].m_width = 8 >> i;
        mips[i].m_height = 8 >> i;
        mips[i].m_size = kisTextureFileImageSize(kisTextureFileFormat::BC1, mips[i].m_width, mips[i].m_height);
        mips[i].m_offset = offset;
        offset += mips[i].m_size;
    }

    file.resize((uint32_t)offset);
    memcpy(file.dataPointer(), &header, sizeof(header));
    memcpy(file.dataPointer() + sizeof(header), mips, sizeof(mips));
    for(uint32_t i = 0; i < nMips; ++i)
    {
        memset(file.dataPointer() + mips[i].m_offset, (int)i, mips[i].m_size);
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static kisTextureFileHeader& headerOf(kisArray<uint8_t>& file)
{
    return *(kisTextureFileHeader*)file.dataPointer();
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static kisTextureFileMip& mipOf(kisArray<uint8_t>& file, uint32_t iMip)
{
    return ((kisTextureFileMip*)(file.dataPointer() + sizeof(kisTextureFileHeader)))[iMip];
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
TEST(TextureFile, Sizes)
{
    TEST_EQUAL(kisTextureFileImageSize(kisTextureFileFormat::BC1, 8, 8), 32ull);
    TEST_EQUAL(kisTextureFileImageSize(kisTextureFileFormat::BC1, 1, 1), 8ull);     // A partial block is a whole block.
    TEST_EQUAL(kisTextureFileImageSize(kisTextureFileFormat::BC7, 5, 4), 32ull);
    TEST_EQUAL(kisTextureFileImageSize(kisTextureFileFormat::ASTC_6x6, 8, 8), 64ull);
    TEST_EQUAL(kisTextureFileImageSize(kisTextureFileFormat::ASTC_4x4, 1024, 512), 524288ull);
    TEST_EQUAL(kisTextureFileImageSize(kisTextureFileFormat::Count, 8, 8), 0ull);

    TEST_EQUAL(kisTextureFileFullMipCount(1024, 512), 11u);
    TEST_EQUAL(kisTextureFileFullMipCount(1, 1), 1u);
    TEST_EQUAL(kisTextureFileFullMipCount(3, 5), 3u);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
TEST(TextureFile, ParsesValidFile)
{
    kisArray<uint8_t> file;
    makeTextureFile(file);
    kisTextureFileView view;

    const bool bParsed = kisTextureFileParse(file.dataPointer(), file.num(), view);
    TEST_TRUE(bParsed);
    if(!bParsed)
    {
        return;
    }

    TEST_EQUAL(view.m_header->m_nMips, 4u);
    TEST_EQUAL(view.m_mips[3].m_width, 1u);
    TEST_EQUAL(((const uint8_t*)view.mipData(2))[0], (uint8_t)2);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
TEST(TextureFile, RejectsBadHeader)
{
    kisTextureFileView view;
    TEST_FALSE(kisTextureFileParse(nullptr, 0, view));

    kisArray<uint8_t> file;
    makeTextureFile(file);
    TEST_FALSE(kisTextureFileParse(file.dataPointer(), 16, view));

    makeTextureFile(file);
    headerOf(file).m_magic = 0;
    TEST_FALSE(kisTextureFileParse(file.dataPointer(), file.num(), view));

    makeTextureFile(file);
    headerOf(file).m_version++;
    TEST_FALSE(kisTextureFileParse(file.dataPointer(), file.num(), view));

    makeTextureFile(file);
    headerOf(file).m_format = kisTextureFileFormat::Count;
    TEST_FALSE(kisTextureFileParse(file.dataPointer(), file.num(), view));

    makeTextureFile(file);
    headerOf(file).m_nMips = 5;     // An 8x8 image has 4 mips.
    TEST_FALSE(kisTextureFileParse(file.dataPointer(), file.num(), view));

    makeTextureFile(file);
    headerOf(file).m_width = 0;
    TEST_FALSE(kisTextureFileParse(file.dataPointer(), file.num(), view));
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
TEST(TextureFile, RejectsBadMips)
{
    kisTextureFileView view;
    kisArray<uint8_t> file;

    makeTextureFile(file);
    file.resize(file.num() - 1);
    TEST_FALSE(kisTextureFileParse(file.dataPointer(), file.num(), view));

    makeTextureFile(file);
    mipOf(file, 1).m_width = 3;
    TEST_FALSE(kisTextureFileParse(file.dataPointer(), file.num(), view));

    makeTextureFile(file);
    mipOf(file, 0).m_size = 16;
    TEST_FALSE(kisTextureFileParse(file.dataPointer(), file.num(), view));

    makeTextureFile(file);
    mipOf(file, 2).m_offset += 4;
    TEST_FALSE(kisTextureFileParse(file.dataPointer(), file.num(), view));

    makeTextureFile(file);
    mipOf(file, 3).m_offset = ~0ull & ~15ull;
    TEST_FALSE(kisTextureFileParse(file.dataPointer(), file.num(), view));
}
