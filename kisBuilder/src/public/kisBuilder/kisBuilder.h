#pragma once

#include <cstdint>

// kisBuilder turns the source assets in data/ into the data a platform loads at runtime.
//
// It is host-side tool code (macOS only): it is the one place that links importers such as assimp,
// and it may use the standard library freely. The runtime never reads source formats.

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
enum class kisBuilderPlatform
{
    macOS,
    iOS,
    iOSSimulator,
};

//--------------------------------------------------------------------------
// Block compression for textures: BC1 (opaque) or BC7 (with alpha) for BC, 6x6 (opaque) or 4x4 (with
// alpha) blocks for ASTC.
//--------------------------------------------------------------------------
enum class kisBuilderTextureCompression
{
    BC,
    ASTC,
};

//--------------------------------------------------------------------------
// Everything that makes a platform's output differ belongs here: the profile is hashed into every
// asset's build key, so changing a setting rebuilds that platform's data. Bump m_version when the
// meaning of a setting changes.
//--------------------------------------------------------------------------
struct kisBuilderPlatformProfile
{
    kisBuilderPlatform m_platform;
    const char* m_name;         // Matches Xcode's PLATFORM_NAME: macosx, iphoneos, iphonesimulator.
    uint32_t m_version;
    kisBuilderTextureCompression m_textureCompression;
};

//--------------------------------------------------------------------------
// Returns the profile for an Xcode PLATFORM_NAME, or nullptr if it is unknown.
//--------------------------------------------------------------------------
const kisBuilderPlatformProfile* kisBuilderFindPlatform(const char* name);

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisBuilderParams
{
    const char* m_sourceDir = nullptr;      // Source assets, e.g. <repo>/data.
    const char* m_outputDir = nullptr;      // Built data for one platform. Created if missing.
    const kisBuilderPlatformProfile* m_platform = nullptr;
    bool m_bForce = false;                  // Rebuild everything, ignoring the manifest.
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisBuilderResult
{
    uint32_t m_nBuilt = 0;
    uint32_t m_nUpToDate = 0;
    uint32_t m_nRemoved = 0;    // Outputs whose source no longer exists.
    uint32_t m_nFailed = 0;

    bool succeeded() const { return m_nFailed == 0; }
};

//--------------------------------------------------------------------------
// Builds every source asset that has a processor into m_outputDir, skipping assets whose build
// key (source contents, processor version and platform profile) matches the manifest from the
// previous build. Outputs keep the source's relative path, with the processor's extension.
//--------------------------------------------------------------------------
kisBuilderResult kisBuilderBuild(const kisBuilderParams& params);
