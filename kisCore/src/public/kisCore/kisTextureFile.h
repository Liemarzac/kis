#pragma once

#include "kisCoreShared.h"

#include <stddef.h>
#include <stdint.h>

// .ktex: a texture built by kisBuilder for one platform, block-compressed, with its whole mip chain.
//
//   kisTextureFileHeader
//   kisTextureFileMip[m_nMips]       mip 0 is the full-size image
//   mip data, each mip starting on a k_kisTextureFileDataAlignment boundary
//
// Little endian. Bump k_kisTextureFileVersion when the layout changes.

static const uint32_t k_kisTextureFileMagic = 'K' | ('T' << 8) | ('E' << 16) | ('X' << 24);
static const uint32_t k_kisTextureFileVersion = 1;
static const uint32_t k_kisTextureFileDataAlignment = 16;
static const uint32_t k_kisTextureFileMaxMips = 16;
static const uint32_t k_kisTextureFileMaxSize = 1 << (k_kisTextureFileMaxMips - 1);

//--------------------------------------------------------------------------
// Values are stored in files: append only.
//--------------------------------------------------------------------------
enum class kisTextureFileFormat : uint32_t
{
    BC1 = 0,            // RGB, 4x4 blocks of 8 bytes.
    BC7 = 1,            // RGBA, 4x4 blocks of 16 bytes.
    ASTC_4x4 = 2,       // RGBA, 16 bytes a block.
    ASTC_6x6 = 3,       // RGBA, 16 bytes a block.
    Count
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisTextureFileHeader
{
    uint32_t m_magic;
    uint32_t m_version;
    kisTextureFileFormat m_format;
    uint32_t m_width;
    uint32_t m_height;
    uint32_t m_nMips;
    uint32_t m_reserved[2];
};
static_assert(sizeof(kisTextureFileHeader) == 32, "kisTextureFileHeader layout is part of the file format");

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisTextureFileMip
{
    uint64_t m_offset;
    uint64_t m_size;
    uint32_t m_width;
    uint32_t m_height;
};
static_assert(sizeof(kisTextureFileMip) == 24, "kisTextureFileMip layout is part of the file format");

//--------------------------------------------------------------------------
// A parsed .ktex. Points into the file's memory.
//--------------------------------------------------------------------------
struct kisTextureFileView
{
    const kisTextureFileHeader* m_header = nullptr;
    const kisTextureFileMip* m_mips = nullptr;
    const uint8_t* m_data = nullptr;

    const void* mipData(uint32_t iMip) const { return m_data + m_mips[iMip].m_offset; }
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisTextureFileBlockSize(kisTextureFileFormat format, uint32_t& blockWidth_out, uint32_t& blockHeight_out, uint32_t& blockBytes_out);

//--------------------------------------------------------------------------
// Size in bytes of one width x height image in format: partial blocks count as whole blocks.
//--------------------------------------------------------------------------
uint64_t kisTextureFileImageSize(kisTextureFileFormat format, uint32_t width, uint32_t height);

//--------------------------------------------------------------------------
// Number of mips in a full chain down to 1x1.
//--------------------------------------------------------------------------
uint32_t kisTextureFileFullMipCount(uint32_t width, uint32_t height);

//--------------------------------------------------------------------------
// Validates a .ktex file held in memory and returns a view on it. Nothing is copied: the data must
// outlive the view. Returns false, and logs why, if the file is not a valid .ktex of the current
// version.
//--------------------------------------------------------------------------
bool kisTextureFileParse(const void* data, size_t size, kisTextureFileView& view_out);
