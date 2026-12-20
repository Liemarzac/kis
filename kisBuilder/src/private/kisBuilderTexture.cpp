#include "kisBuilderPrivate.h"

#include <kisCore/kisTextureFile.h>

#include <astcenc.h>
#include <bc7enc.h>
#include <rgbcx.h>

#include <string.h>

// Quality settings: raise them for better textures at the cost of build time. Changing one changes
// the output, so bump k_kisBuilderTextureProcessorVersion with it.
static const uint32_t k_kisBuilderBC1Level = 10;                       // rgbcx: 0 (fastest) to 18.
static const uint32_t k_kisBuilderBC7UberLevel = 1;                    // bc7enc: 0 (fastest) to 4.
static const float k_kisBuilderASTCQuality = ASTCENC_PRE_MEDIUM;

//--------------------------------------------------------------------------
// An 8-bit RGBA image, rows from top to bottom.
//--------------------------------------------------------------------------
struct kisBuilderImage
{
    uint32_t m_width = 0;
    uint32_t m_height = 0;
    kisArray<uint8_t> m_pixels;

    const uint8_t* pixel(uint32_t x, uint32_t y) const { return m_pixels.dataPointer() + ((size_t)y * m_width + x) * 4; }
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static uint32_t kisBuilderReadU16(const uint8_t* bytes)
{
    return bytes[0] | (bytes[1] << 8);
}

//--------------------------------------------------------------------------
// Decodes a TGA file: true color (24 or 32 bits) or grayscale (8 bits), uncompressed or RLE.
//--------------------------------------------------------------------------
static bool kisBuilderDecodeTga(const kisArray<uint8_t>& file, kisBuilderImage& image_out, kisBuilderErrorString& error_out)
{
    const uint8_t* bytes = file.dataPointer();
    const size_t size = file.num();
    if(size < 18)
    {
        error_out.concat("TGA file too small");
        return false;
    }

    const uint32_t idLength = bytes[0];
    const uint32_t colorMapType = bytes[1];
    const uint32_t imageType = bytes[2];
    const uint32_t colorMapLength = kisBuilderReadU16(bytes + 5);
    const uint32_t colorMapEntryBits = bytes[7];
    const uint32_t width = kisBuilderReadU16(bytes + 12);
    const uint32_t height = kisBuilderReadU16(bytes + 14);
    const uint32_t pixelBits = bytes[16];
    const uint32_t descriptor = bytes[17];

    const bool bRle = imageType == 10 || imageType == 11;
    const bool bGray = imageType == 3 || imageType == 11;
    if(imageType != 2 && imageType != 3 && imageType != 10 && imageType != 11)
    {
        error_out.concat("TGA image type %u is not supported: use true color or grayscale", imageType);
        return false;
    }
    if(bGray ? pixelBits != 8 : (pixelBits != 24 && pixelBits != 32))
    {
        error_out.concat("TGA with %u bits a pixel is not supported", pixelBits);
        return false;
    }
    if((descriptor & 0x10) != 0)
    {
        error_out.concat("right-to-left TGA is not supported");
        return false;
    }
    if(width == 0 || height == 0 || width > k_kisTextureFileMaxSize || height > k_kisTextureFileMaxSize)
    {
        error_out.concat("TGA size %ux%u is not supported", width, height);
        return false;
    }

    const uint32_t bytesPerPixel = pixelBits / 8;
    // 32-bit pixels with no alpha bits in the descriptor carry no alpha.
    const bool bHasAlphaChannel = bytesPerPixel == 4 && (descriptor & 0x0f) != 0;
    const bool bTopToBottom = (descriptor & 0x20) != 0;

    size_t read = 18 + idLength + (colorMapType != 0 ? colorMapLength * ((colorMapEntryBits + 7) / 8) : 0);
    const uint32_t nPixels = width * height;

    image_out.m_width = width;
    image_out.m_height = height;
    image_out.m_pixels.resize(nPixels * 4);

    uint32_t iPixel = 0;
    while(iPixel < nPixels)
    {
        // An RLE packet is one pixel repeated or a run of raw pixels; uncompressed data is one long run.
        uint32_t count = nPixels - iPixel;
        bool bRepeat = false;
        if(bRle)
        {
            if(read >= size)
            {
                break;
            }
            const uint8_t packet = bytes[read++];
            count = kisMin((uint32_t)(packet & 0x7f) + 1, nPixels - iPixel);
            bRepeat = (packet & 0x80) != 0;
        }

        const size_t packetBytes = (size_t)(bRepeat ? 1 : count) * bytesPerPixel;
        if(packetBytes > size - read)
        {
            break;
        }

        for(uint32_t i = 0; i < count; ++i, ++iPixel)
        {
            const uint8_t* source = bytes + read + (bRepeat ? 0 : (size_t)i * bytesPerPixel);
            const uint32_t x = iPixel % width;
            const uint32_t y = bTopToBottom ? iPixel / width : height - 1 - iPixel / width;
            uint8_t* pixel = image_out.m_pixels.dataPointer() + ((size_t)y * width + x) * 4;

            if(bGray)
            {
                pixel[0] = pixel[1] = pixel[2] = source[0];
                pixel[3] = 255;
            }
            else
            {
                // Stored as BGR(A).
                pixel[0] = source[2];
                pixel[1] = source[1];
                pixel[2] = source[0];
                pixel[3] = bHasAlphaChannel ? source[3] : 255;
            }
        }
        read += packetBytes;
    }

    if(iPixel < nPixels)
    {
        error_out.concat("TGA pixel data truncated");
        return false;
    }
    return true;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static bool kisBuilderImageHasAlpha(const kisBuilderImage& image)
{
    const uint8_t* pixels = image.m_pixels.dataPointer();
    for(uint32_t i = 3; i < image.m_pixels.num(); i += 4)
    {
        if(pixels[i] != 255)
        {
            return true;
        }
    }
    return false;
}

//--------------------------------------------------------------------------
// Halves the image with a 2x2 box filter; an odd last row or column is averaged with itself.
//--------------------------------------------------------------------------
static void kisBuilderDownsample(const kisBuilderImage& source, kisBuilderImage& mip_out)
{
    mip_out.m_width = kisMax(source.m_width / 2, (uint32_t)1);
    mip_out.m_height = kisMax(source.m_height / 2, (uint32_t)1);
    mip_out.m_pixels.resize(mip_out.m_width * mip_out.m_height * 4);

    uint8_t* write = mip_out.m_pixels.dataPointer();
    for(uint32_t y = 0; y < mip_out.m_height; ++y)
    {
        const uint32_t y0 = kisMin(y * 2, source.m_height - 1);
        const uint32_t y1 = kisMin(y * 2 + 1, source.m_height - 1);
        for(uint32_t x = 0; x < mip_out.m_width; ++x)
        {
            const uint32_t x0 = kisMin(x * 2, source.m_width - 1);
            const uint32_t x1 = kisMin(x * 2 + 1, source.m_width - 1);
            for(uint32_t c = 0; c < 4; ++c)
            {
                const uint32_t sum = source.pixel(x0, y0)[c] + source.pixel(x1, y0)[c] + source.pixel(x0, y1)[c] + source.pixel(x1, y1)[c];
                *write++ = (uint8_t)((sum + 2) / 4);
            }
        }
    }
}

//--------------------------------------------------------------------------
// BC1 or BC7, one 4x4 block at a time. Blocks over the image's edge repeat its last row and column.
//--------------------------------------------------------------------------
static void kisBuilderEncodeBC(const kisBuilderImage& image, kisTextureFileFormat format, uint8_t* output)
{
    static bool s_bInitialized = false;
    if(!s_bInitialized)
    {
        rgbcx::init();
        bc7enc_compress_block_init();
        s_bInitialized = true;
    }

    bc7enc_compress_block_params bc7Params;
    bc7enc_compress_block_params_init(&bc7Params);
    bc7Params.m_uber_level = k_kisBuilderBC7UberLevel;

    const uint32_t blockBytes = format == kisTextureFileFormat::BC1 ? 8 : 16;
    for(uint32_t by = 0; by < image.m_height; by += 4)
    {
        for(uint32_t bx = 0; bx < image.m_width; bx += 4)
        {
            uint8_t block[16 * 4];
            for(uint32_t y = 0; y < 4; ++y)
            {
                for(uint32_t x = 0; x < 4; ++x)
                {
                    memcpy(block + (y * 4 + x) * 4, image.pixel(kisMin(bx + x, image.m_width - 1), kisMin(by + y, image.m_height - 1)), 4);
                }
            }

            if(format == kisTextureFileFormat::BC1)
            {
                rgbcx::encode_bc1(k_kisBuilderBC1Level, output, block, false, false);
            }
            else
            {
                bc7enc_compress_block(output, block, &bc7Params);
            }
            output += blockBytes;
        }
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static bool kisBuilderEncodeASTC(astcenc_context* context, const kisBuilderImage& image, uint8_t* output, size_t outputSize, kisBuilderErrorString& error_out)
{
    void* slice = (void*)image.m_pixels.dataPointer();
    astcenc_image astcImage = { image.m_width, image.m_height, 1, ASTCENC_TYPE_U8, &slice };
    const astcenc_swizzle swizzle = { ASTCENC_SWZ_R, ASTCENC_SWZ_G, ASTCENC_SWZ_B, ASTCENC_SWZ_A };

    astcenc_error error = astcenc_compress_image(context, &astcImage, &swizzle, output, outputSize, 0);
    if(error == ASTCENC_SUCCESS)
    {
        error = astcenc_compress_reset(context);
    }
    if(error != ASTCENC_SUCCESS)
    {
        error_out.concat("astcenc: %s", astcenc_get_error_string(error));
        return false;
    }
    return true;
}

//--------------------------------------------------------------------------
// Builds a .ktex from a TGA: the full mip chain, block-compressed for the platform.
//--------------------------------------------------------------------------
bool kisBuilderProcessTexture(const kisBuilderContext& context, const char* sourceRelPath,
                              kisArray<uint8_t>& output_out, kisBuilderErrorString& error_out)
{
    kisBuilderPathString sourcePath;
    kisArray<uint8_t> file;
    if(!kisBuilderPathJoin(context.m_sourceDir.c_str(), sourceRelPath, sourcePath) || !kisBuilderReadFile(sourcePath.c_str(), file))
    {
        error_out.concat("cannot read file");
        return false;
    }

    kisBuilderImage mips[2];
    if(!kisBuilderDecodeTga(file, mips[0], error_out))
    {
        return false;
    }

    const bool bHasAlpha = kisBuilderImageHasAlpha(mips[0]);
    kisTextureFileFormat format;
    if(context.m_platform->m_textureCompression == kisBuilderTextureCompression::BC)
    {
        format = bHasAlpha ? kisTextureFileFormat::BC7 : kisTextureFileFormat::BC1;
    }
    else
    {
        format = bHasAlpha ? kisTextureFileFormat::ASTC_4x4 : kisTextureFileFormat::ASTC_6x6;
    }

    astcenc_context* astcContext = nullptr;
    if(format == kisTextureFileFormat::ASTC_4x4 || format == kisTextureFileFormat::ASTC_6x6)
    {
        uint32_t blockWidth, blockHeight, blockBytes;
        kisTextureFileBlockSize(format, blockWidth, blockHeight, blockBytes);

        astcenc_config config;
        astcenc_error error = astcenc_config_init(ASTCENC_PRF_LDR, blockWidth, blockHeight, 1, k_kisBuilderASTCQuality, 0, &config);
        if(error == ASTCENC_SUCCESS)
        {
            error = astcenc_context_alloc(&config, 1, &astcContext, nullptr);
        }
        if(error != ASTCENC_SUCCESS)
        {
            error_out.concat("astcenc: %s", astcenc_get_error_string(error));
            return false;
        }
    }

    // Header and mip table first; each mip's entry is filled once its data is appended.
    kisTextureFileHeader header;
    memset(&header, 0, sizeof(header));
    header.m_magic = k_kisTextureFileMagic;
    header.m_version = k_kisTextureFileVersion;
    header.m_format = format;
    header.m_width = mips[0].m_width;
    header.m_height = mips[0].m_height;
    header.m_nMips = kisTextureFileFullMipCount(header.m_width, header.m_height);

    output_out.resize(0);
    output_out.add((const uint8_t*)&header, sizeof(header));
    const uint32_t tableOffset = output_out.num();
    output_out.resize(tableOffset + header.m_nMips * sizeof(kisTextureFileMip));

    bool bSucceeded = true;
    for(uint32_t iMip = 0; iMip < header.m_nMips && bSucceeded; ++iMip)
    {
        kisBuilderImage& image = mips[iMip % 2];
        if(iMip > 0)
        {
            kisBuilderDownsample(mips[(iMip - 1) % 2], image);
        }

        kisTextureFileMip mip;
        mip.m_width = image.m_width;
        mip.m_height = image.m_height;
        mip.m_size = kisTextureFileImageSize(format, image.m_width, image.m_height);
        mip.m_offset = (output_out.num() + k_kisTextureFileDataAlignment - 1) & ~(uint64_t)(k_kisTextureFileDataAlignment - 1);
        output_out.resize((uint32_t)(mip.m_offset + mip.m_size));

        uint8_t* data = output_out.dataPointer() + mip.m_offset;
        if(astcContext != nullptr)
        {
            bSucceeded = kisBuilderEncodeASTC(astcContext, image, data, mip.m_size, error_out);
        }
        else
        {
            kisBuilderEncodeBC(image, format, data);
        }

        memcpy(output_out.dataPointer() + tableOffset + iMip * sizeof(kisTextureFileMip), &mip, sizeof(mip));
    }

    if(astcContext != nullptr)
    {
        astcenc_context_free(astcContext);
    }
    return bSucceeded;
}
