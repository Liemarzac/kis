#include "kisTextureFile.h"

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisTextureFileBlockSize(kisTextureFileFormat format, uint32_t& blockWidth_out, uint32_t& blockHeight_out, uint32_t& blockBytes_out)
{
    switch(format)
    {
        case kisTextureFileFormat::BC1:         blockWidth_out = 4; blockHeight_out = 4; blockBytes_out = 8;  return;
        case kisTextureFileFormat::BC7:         blockWidth_out = 4; blockHeight_out = 4; blockBytes_out = 16; return;
        case kisTextureFileFormat::ASTC_4x4:    blockWidth_out = 4; blockHeight_out = 4; blockBytes_out = 16; return;
        case kisTextureFileFormat::ASTC_6x6:    blockWidth_out = 6; blockHeight_out = 6; blockBytes_out = 16; return;
        default:                                blockWidth_out = 0; blockHeight_out = 0; blockBytes_out = 0;  return;
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
uint64_t kisTextureFileImageSize(kisTextureFileFormat format, uint32_t width, uint32_t height)
{
    uint32_t blockWidth, blockHeight, blockBytes;
    kisTextureFileBlockSize(format, blockWidth, blockHeight, blockBytes);
    if(blockBytes == 0)
    {
        return 0;
    }
    const uint64_t nBlocksX = (width + blockWidth - 1) / blockWidth;
    const uint64_t nBlocksY = (height + blockHeight - 1) / blockHeight;
    return nBlocksX * nBlocksY * blockBytes;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
uint32_t kisTextureFileFullMipCount(uint32_t width, uint32_t height)
{
    uint32_t size = width > height ? width : height;
    uint32_t nMips = 1;
    while(size > 1)
    {
        size >>= 1;
        nMips++;
    }
    return nMips;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisTextureFileParse(const void* data, size_t size, kisTextureFileView& view_out)
{
    view_out = kisTextureFileView();

    if(data == nullptr || size < sizeof(kisTextureFileHeader))
    {
        kisLogError("ktex: file too small (%zu bytes)", size);
        return false;
    }

    const uint8_t* bytes = (const uint8_t*)data;
    const kisTextureFileHeader* header = (const kisTextureFileHeader*)bytes;

    if(header->m_magic != k_kisTextureFileMagic)
    {
        kisLogError("ktex: bad magic");
        return false;
    }

    if(header->m_version != k_kisTextureFileVersion)
    {
        kisLogError("ktex: version %u, expected %u: rebuild the data", header->m_version, k_kisTextureFileVersion);
        return false;
    }

    if((uint32_t)header->m_format >= (uint32_t)kisTextureFileFormat::Count)
    {
        kisLogError("ktex: unknown format %u", (uint32_t)header->m_format);
        return false;
    }

    if(header->m_width == 0 || header->m_height == 0 || header->m_width > k_kisTextureFileMaxSize || header->m_height > k_kisTextureFileMaxSize)
    {
        kisLogError("ktex: bad size %ux%u", header->m_width, header->m_height);
        return false;
    }

    if(header->m_nMips == 0 || header->m_nMips > kisTextureFileFullMipCount(header->m_width, header->m_height))
    {
        kisLogError("ktex: bad mip count %u for %ux%u", header->m_nMips, header->m_width, header->m_height);
        return false;
    }

    const uint64_t mipTableSize = (uint64_t)header->m_nMips * sizeof(kisTextureFileMip);
    if(mipTableSize > size - sizeof(kisTextureFileHeader))
    {
        kisLogError("ktex: mip table truncated");
        return false;
    }

    const kisTextureFileMip* mips = (const kisTextureFileMip*)(bytes + sizeof(kisTextureFileHeader));

    for(uint32_t i = 0; i < header->m_nMips; ++i)
    {
        const kisTextureFileMip& mip = mips[i];

        const uint32_t expectedWidth = header->m_width >> i > 0 ? header->m_width >> i : 1;
        const uint32_t expectedHeight = header->m_height >> i > 0 ? header->m_height >> i : 1;
        if(mip.m_width != expectedWidth || mip.m_height != expectedHeight)
        {
            kisLogError("ktex: mip %u is %ux%u, expected %ux%u", i, mip.m_width, mip.m_height, expectedWidth, expectedHeight);
            return false;
        }

        if(mip.m_size != kisTextureFileImageSize(header->m_format, mip.m_width, mip.m_height))
        {
            kisLogError("ktex: mip %u has the wrong size", i);
            return false;
        }

        if(mip.m_offset > size || mip.m_size > size - mip.m_offset || (mip.m_offset % k_kisTextureFileDataAlignment) != 0)
        {
            kisLogError("ktex: mip %u data is out of bounds or misaligned", i);
            return false;
        }
    }

    view_out.m_header = header;
    view_out.m_mips = mips;
    view_out.m_data = bytes;
    return true;
}
