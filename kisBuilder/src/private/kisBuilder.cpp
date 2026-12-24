#include "kisBuilderPrivate.h"

#include <kisCore/kisCore.h>
#include <kisCore/kisFixedHashMap.h>
#include <kisCore/kisHash.h>
#include <kisCore/kisMem.h>
#include <kisCore/kisMeshFile.h>
#include <kisCore/kisTextureFile.h>

#include <dirent.h>
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static const kisBuilderPlatformProfile k_kisBuilderPlatforms[] =
{
    // MoltenVK on iOS has no BC formats, the Simulator included.
    { kisBuilderPlatform::macOS,        "macosx",          1, kisBuilderTextureCompression::BC },
    { kisBuilderPlatform::iOS,          "iphoneos",        1, kisBuilderTextureCompression::ASTC },
    { kisBuilderPlatform::iOSSimulator, "iphonesimulator", 1, kisBuilderTextureCompression::ASTC },
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static const uint32_t k_kisBuilderMeshProcessorVersion = 4;     // 2: texture references point at .ktex outputs. 3: V flipped to the GPU's top-left origin. 4: normal Y no longer negated.
static const uint32_t k_kisBuilderTextureProcessorVersion = 1;
static const uint32_t k_kisBuilderCopyProcessorVersion = 1;

static const kisBuilderProcessor k_kisBuilderProcessors[] =
{
    // The .kmesh format version is part of the processor version, so a format change rebuilds every mesh.
    { "mesh", (k_kisMeshFileVersion << 16) | k_kisBuilderMeshProcessorVersion, { ".fbx", ".obj" }, ".kmesh", kisBuilderProcessMesh },

    // The .ktex format version is part of the processor version, so a format change rebuilds every texture.
    { "texture", (k_kisTextureFileVersion << 16) | k_kisBuilderTextureProcessorVersion, { ".tga" }, ".ktex", kisBuilderProcessTexture },

    // Files the runtime reads as they are. Shaders get their own processor when compile.sh moves into the builder.
    { "copy", k_kisBuilderCopyProcessorVersion, { ".spv" }, nullptr, kisBuilderProcessCopy },
};

static const char* k_kisBuilderManifestName = "kisBuilder.manifest";
static const char* k_kisBuilderManifestHeader = "kisBuilder manifest 1";

// Most outputs one platform's built data can hold: the capacity of the manifest's hash map.
static const uint32_t k_kisBuilderMaxAssets = 4096;

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
const kisBuilderPlatformProfile* kisBuilderFindPlatform(const char* name)
{
    for(const kisBuilderPlatformProfile& profile : k_kisBuilderPlatforms)
    {
        if(name != nullptr && strcmp(profile.m_name, name) == 0)
        {
            return &profile;
        }
    }
    return nullptr;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisBuilderReadFile(const char* path, kisArray<uint8_t>& bytes_out)
{
    FILE* file = fopen(path, "rb");
    if(file == nullptr)
    {
        return false;
    }

    bool bRead = false;
    if(fseeko(file, 0, SEEK_END) == 0)
    {
        const off_t size = ftello(file);
        if(size >= 0 && size < UINT32_MAX && fseeko(file, 0, SEEK_SET) == 0)
        {
            bytes_out.resize((uint32_t)size);
            bRead = fread(bytes_out.dataPointer(), 1, (size_t)size, file) == (size_t)size;
        }
    }

    fclose(file);
    return bRead;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisBuilderProcessCopy(const kisBuilderContext& context, const char* sourceRelPath,
                           kisArray<uint8_t>& output_out, kisBuilderErrorString& error_out)
{
    kisBuilderPathString sourcePath;
    if(!kisBuilderPathJoin(context.m_sourceDir.c_str(), sourceRelPath, sourcePath) || !kisBuilderReadFile(sourcePath.c_str(), output_out))
    {
        error_out.concat("cannot read file");
        return false;
    }
    return true;
}

//--------------------------------------------------------------------------
// Creates path and its missing parent folders, like mkdir -p.
//--------------------------------------------------------------------------
static bool kisBuilderMakeDirs(const char* path)
{
    if(path[0] == '\0')
    {
        return false;
    }

    kisBuilderPathString partial;
    partial.concat("%s", path);
    char* buffer = (char*)partial.c_str();

    for(char* p = buffer + 1; ; ++p)
    {
        if(*p == '/' || *p == '\0')
        {
            const char saved = *p;
            *p = '\0';
            if(mkdir(buffer, 0755) != 0 && errno != EEXIST)
            {
                return false;
            }
            *p = saved;
            if(saved == '\0')
            {
                break;
            }
        }
    }

    struct stat info;
    return stat(path, &info) == 0 && S_ISDIR(info.st_mode);
}

//--------------------------------------------------------------------------
// Removes the folders of outputRelPath, deepest first, while they are empty: a removed output must
// not leave an empty folder that would be shipped.
//--------------------------------------------------------------------------
static void kisBuilderRemoveEmptyDirs(const char* outputDir, const char* outputRelPath)
{
    kisBuilderPathString dir;
    if(!kisBuilderPathJoin(outputDir, outputRelPath, dir))
    {
        return;
    }

    char* buffer = (char*)dir.c_str();
    const size_t rootLength = strlen(outputDir);
    for(char* slash = strrchr(buffer, '/'); slash != nullptr && (size_t)(slash - buffer) > rootLength; slash = strrchr(buffer, '/'))
    {
        *slash = '\0';
        if(rmdir(buffer) != 0)
        {
            break;      // Not empty (or not removable): its parents are not empty either.
        }
    }
}

//--------------------------------------------------------------------------
// Writes next to the destination and renames, so an interrupted build never leaves a partial file.
//--------------------------------------------------------------------------
static bool kisBuilderWriteFile(const char* path, const kisArray<uint8_t>& bytes)
{
    kisBuilderPathString dir;
    dir.concat("%s", path);
    const char* lastSlash = strrchr(dir.c_str(), '/');
    if(lastSlash != nullptr && lastSlash != dir.c_str())
    {
        *(char*)lastSlash = '\0';
        if(!kisBuilderMakeDirs(dir.c_str()))
        {
            return false;
        }
    }

    kisBuilderPathString tmpPath;
    tmpPath.concat("%s.tmp", path);

    FILE* file = fopen(tmpPath.c_str(), "wb");
    if(file == nullptr)
    {
        return false;
    }
    const bool bWritten = fwrite(bytes.dataPointer(), 1, bytes.num(), file) == bytes.num();
    const bool bClosed = fclose(file) == 0;

    if(!bWritten || !bClosed || rename(tmpPath.c_str(), path) != 0)
    {
        unlink(tmpPath.c_str());
        return false;
    }
    return true;
}

//--------------------------------------------------------------------------
// 64-bit FNV-1a. Only used to detect changes between builds, not for security.
//--------------------------------------------------------------------------
struct kisBuilderHash
{
    uint64_t m_value = 0xcbf29ce484222325ull;

    void add(const void* data, size_t size)
    {
        const uint8_t* bytes = (const uint8_t*)data;
        for(size_t i = 0; i < size; ++i)
        {
            m_value ^= bytes[i];
            m_value *= 0x100000001b3ull;
        }
    }

    void add(const char* str) { add(str, strlen(str) + 1); }
    void add(uint32_t value) { add(&value, sizeof(value)); }
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisBuilderManifestEntry
{
    uint64_t m_key = 0;                     // Build key of the output.
    kisFilePathString m_outputRelPath;
    kisFilePathString m_sourceRelPath;
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static uint32_t kisBuilderManifestBucket(uint64_t pathHash)
{
    return (uint32_t)(pathHash ^ (pathHash >> 32));
}

// Keyed by the hash of the output's relative path. Iterates in insertion order.
typedef kisFixedHashMap<uint64_t, kisBuilderManifestEntry, k_kisBuilderMaxAssets, kisBuilderManifestBucket> kisBuilderManifest;

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static kisBuilderManifestEntry* kisBuilderManifestFind(kisBuilderManifest& manifest, const char* outputRelPath)
{
    kisBuilderManifest::Iterator itr = manifest.find(kisHashStringAsUInt64(outputRelPath));
    if(!itr.isValid() || !(itr.getValue().m_outputRelPath == outputRelPath))
    {
        return nullptr;
    }
    return &itr.getValue();
}

//--------------------------------------------------------------------------
// Returns false, and logs why, if the manifest is full or another output path has the same hash.
//--------------------------------------------------------------------------
static bool kisBuilderManifestAdd(kisBuilderManifest& manifest, const kisBuilderManifestEntry& entry)
{
    const uint64_t pathHash = kisHashStringAsUInt64(entry.m_outputRelPath.c_str());
    kisBuilderManifest::Iterator existing = manifest.find(pathHash);
    if(existing.isValid())
    {
        kisLogError("kisBuilder: %s and %s have the same path hash", existing.getValue().m_outputRelPath.c_str(), entry.m_outputRelPath.c_str());
        return false;
    }
    if(manifest.getNumKeys() >= k_kisBuilderMaxAssets)
    {
        kisLogError("kisBuilder: more than %u outputs: raise k_kisBuilderMaxAssets", k_kisBuilderMaxAssets);
        return false;
    }

    manifest.add(pathHash).getValue() = entry;
    return true;
}

//--------------------------------------------------------------------------
// Loads the previous build's manifest. A missing manifest, or one from an older builder or another
// platform, leaves the manifest empty: everything is rebuilt.
//--------------------------------------------------------------------------
static void kisBuilderLoadManifest(const char* path, const char* platformName, kisBuilderManifest& manifest_out)
{
    FILE* file = fopen(path, "r");
    if(file == nullptr)
    {
        return;
    }

    char line[2 * k_kisCoreMaxPathSize + 64];
    kisStringANSIStatic<128> header;
    header.concat("%s %s\n", k_kisBuilderManifestHeader, platformName);

    if(fgets(line, sizeof(line), file) != nullptr && header == line)
    {
        while(fgets(line, sizeof(line), file) != nullptr)
        {
            // key \t output \t source \n
            char* outputRelPath = strchr(line, '\t');
            char* sourceRelPath = outputRelPath != nullptr ? strchr(outputRelPath + 1, '\t') : nullptr;
            char* end = sourceRelPath != nullptr ? strchr(sourceRelPath + 1, '\n') : nullptr;
            if(end == nullptr)
            {
                continue;
            }
            *outputRelPath++ = '\0';
            *sourceRelPath++ = '\0';
            *end = '\0';

            kisBuilderManifestEntry entry;
            entry.m_key = strtoull(line, nullptr, 16);
            entry.m_outputRelPath.concat("%s", outputRelPath);
            entry.m_sourceRelPath.concat("%s", sourceRelPath);
            if(!kisBuilderManifestAdd(manifest_out, entry))
            {
                break;
            }
        }
    }

    fclose(file);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static bool kisBuilderSaveManifest(const char* path, const char* platformName, kisBuilderManifest& manifest)
{
    kisBuilderPathString tmpPath;
    tmpPath.concat("%s.tmp", path);

    FILE* file = fopen(tmpPath.c_str(), "w");
    if(file == nullptr)
    {
        return false;
    }

    fprintf(file, "%s %s\n", k_kisBuilderManifestHeader, platformName);
    for(kisBuilderManifest::Iterator itr = manifest.begin(); itr.isValid(); ++itr)
    {
        const kisBuilderManifestEntry& entry = itr.getValue();
        fprintf(file, "%016" PRIx64 "\t%s\t%s\n", entry.m_key, entry.m_outputRelPath.c_str(), entry.m_sourceRelPath.c_str());
    }

    const bool bWritten = ferror(file) == 0;
    const bool bClosed = fclose(file) == 0;
    if(!bWritten || !bClosed || rename(tmpPath.c_str(), path) != 0)
    {
        unlink(tmpPath.c_str());
        return false;
    }
    return true;
}

//--------------------------------------------------------------------------
// Returns the extension of a path's file name, with the dot, or an empty string.
//--------------------------------------------------------------------------
static const char* kisBuilderExtension(const char* path)
{
    const char* slash = strrchr(path, '/');
    const char* name = slash != nullptr ? slash + 1 : path;
    const char* dot = strrchr(name, '.');
    return dot != nullptr && dot != name ? dot : path + strlen(path);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static const kisBuilderProcessor* kisBuilderFindProcessor(const char* sourceRelPath)
{
    const char* extension = kisBuilderExtension(sourceRelPath);

    for(const kisBuilderProcessor& processor : k_kisBuilderProcessors)
    {
        for(const char* processorExtension : processor.m_sourceExtensions)
        {
            if(processorExtension != nullptr && strcasecmp(processorExtension, extension) == 0)
            {
                return &processor;
            }
        }
    }
    return nullptr;
}

//--------------------------------------------------------------------------
// Adds the regular files under sourceDir/relDir to sources_out, as paths relative to sourceDir.
// Hidden files and folders (.DS_Store, .git, ...) are skipped. Returns the number of entries that
// could not be visited.
//--------------------------------------------------------------------------
static uint32_t kisBuilderCollectSources(const char* sourceDir, const char* relDir, kisArray<kisFilePathString>& sources_out)
{
    kisBuilderPathString dirPath;
    if(!kisBuilderPathJoin(sourceDir, relDir, dirPath))
    {
        kisLogError("kisBuilder: path too long: %s/%s", sourceDir, relDir);
        return 1;
    }

    DIR* dir = opendir(dirPath.c_str());
    if(dir == nullptr)
    {
        kisLogError("kisBuilder: cannot open folder %s", dirPath.c_str());
        return 1;
    }

    uint32_t nFailed = 0;
    while(const dirent* dirEntry = readdir(dir))
    {
        if(dirEntry->d_name[0] == '.')
        {
            continue;
        }

        kisFilePathString relPath;
        if(!kisBuilderPathJoin(relDir, dirEntry->d_name, relPath))
        {
            kisLogError("kisBuilder: path longer than %zu characters: %s/%s", k_kisCoreMaxPathSize - 1, relDir, dirEntry->d_name);
            nFailed++;
            continue;
        }

        bool bIsDir = dirEntry->d_type == DT_DIR;
        bool bIsFile = dirEntry->d_type == DT_REG;
        if(dirEntry->d_type == DT_LNK || dirEntry->d_type == DT_UNKNOWN)
        {
            // Links to files are followed; links to folders are not, so a cycle cannot loop forever.
            kisBuilderPathString path;
            struct stat info;
            bIsFile = kisBuilderPathJoin(sourceDir, relPath.c_str(), path) && stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode);
            bIsDir = dirEntry->d_type == DT_UNKNOWN && !bIsFile && stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
        }

        if(bIsDir)
        {
            nFailed += kisBuilderCollectSources(sourceDir, relPath.c_str(), sources_out);
        }
        else if(bIsFile)
        {
            sources_out.add(relPath);
        }
    }

    closedir(dir);
    return nFailed;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static int kisBuilderComparePaths(const void* a, const void* b)
{
    return strcmp(((const kisFilePathString*)a)->c_str(), ((const kisFilePathString*)b)->c_str());
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static kisBuilderResult kisBuilderBuildInto(const kisBuilderPlatformProfile& platform, const char* sourceDir, const char* outputDir, bool bForce,
                                            kisBuilderManifest& previousManifest, kisBuilderManifest& manifest)
{
    kisBuilderResult result;

    kisBuilderPathString manifestPath;
    kisBuilderPathJoin(outputDir, k_kisBuilderManifestName, manifestPath);
    if(!bForce)
    {
        kisBuilderLoadManifest(manifestPath.c_str(), platform.m_name, previousManifest);
    }

    // Visit sources in a stable order so logs and manifests are deterministic.
    kisArray<kisFilePathString> sources;
    result.m_nFailed += kisBuilderCollectSources(sourceDir, "", sources);
    if(sources.num() > 1)
    {
        qsort(sources.dataPointer(), sources.num(), sizeof(kisFilePathString), kisBuilderComparePaths);
    }

    kisBuilderContext context;
    context.m_platform = &platform;
    context.m_sourceDir.concat("%s", sourceDir);

    kisArray<uint8_t> sourceBytes;
    kisArray<uint8_t> output;

    for(const kisFilePathString& sourceRelPath : sources)
    {
        const kisBuilderProcessor* processor = kisBuilderFindProcessor(sourceRelPath.c_str());
        if(processor == nullptr)
        {
            continue;   // Source-only file (.blend, .vert, ...): nothing to ship.
        }

        kisBuilderManifestEntry entry;
        entry.m_sourceRelPath = sourceRelPath;
        if(processor->m_outputExtension == nullptr)
        {
            entry.m_outputRelPath = sourceRelPath;
        }
        else
        {
            const int stemLength = (int)(kisBuilderExtension(sourceRelPath.c_str()) - sourceRelPath.c_str());
            entry.m_outputRelPath.concat("%.*s%s", stemLength, sourceRelPath.c_str(), processor->m_outputExtension);
        }

        const kisBuilderManifestEntry* otherSource = kisBuilderManifestFind(manifest, entry.m_outputRelPath.c_str());
        if(otherSource != nullptr)
        {
            kisLogError("kisBuilder: %s and %s both build %s", otherSource->m_sourceRelPath.c_str(), sourceRelPath.c_str(), entry.m_outputRelPath.c_str());
            result.m_nFailed++;
            continue;
        }

        kisBuilderPathString sourcePath;
        kisBuilderPathString outputPath;
        if(!kisBuilderPathJoin(sourceDir, sourceRelPath.c_str(), sourcePath) || !kisBuilderPathJoin(outputDir, entry.m_outputRelPath.c_str(), outputPath))
        {
            kisLogError("kisBuilder: path too long for %s", sourceRelPath.c_str());
            result.m_nFailed++;
            continue;
        }

        if(!kisBuilderReadFile(sourcePath.c_str(), sourceBytes))
        {
            kisLogError("kisBuilder: cannot read %s", sourceRelPath.c_str());
            result.m_nFailed++;
            continue;
        }

        kisBuilderHash hash;
        hash.add(processor->m_name);
        hash.add(processor->m_version);
        hash.add(platform.m_name);
        hash.add(platform.m_version);
        hash.add((uint32_t)platform.m_textureCompression);
        hash.add(sourceRelPath.c_str());
        hash.add(sourceBytes.dataPointer(), sourceBytes.num());
        entry.m_key = hash.m_value;

        const kisBuilderManifestEntry* previous = kisBuilderManifestFind(previousManifest, entry.m_outputRelPath.c_str());
        if(previous != nullptr && previous->m_key == entry.m_key && access(outputPath.c_str(), F_OK) == 0)
        {
            if(!kisBuilderManifestAdd(manifest, entry))
            {
                result.m_nFailed++;
                continue;
            }
            result.m_nUpToDate++;
            continue;
        }

        output.resize(0);
        kisBuilderErrorString error;
        if(!processor->m_process(context, sourceRelPath.c_str(), output, error))
        {
            kisLogError("kisBuilder: %s: %s", sourceRelPath.c_str(), error.c_str());
            unlink(outputPath.c_str());     // Never leave a stale output behind a failed build.
            result.m_nFailed++;
            continue;
        }

        if(!kisBuilderWriteFile(outputPath.c_str(), output))
        {
            kisLogError("kisBuilder: cannot write %s", outputPath.c_str());
            result.m_nFailed++;
            continue;
        }

        if(!kisBuilderManifestAdd(manifest, entry))
        {
            result.m_nFailed++;
            continue;
        }
        result.m_nBuilt++;
        kisLog("kisBuilder: built %s -> %s (%s)", sourceRelPath.c_str(), entry.m_outputRelPath.c_str(), processor->m_name);
    }

    // Delete outputs whose source is gone.
    for(kisBuilderManifest::Iterator itr = previousManifest.begin(); itr.isValid(); ++itr)
    {
        const kisFilePathString& outputRelPath = itr.getValue().m_outputRelPath;
        kisBuilderPathString outputPath;
        if(kisBuilderManifestFind(manifest, outputRelPath.c_str()) == nullptr &&
           kisBuilderPathJoin(outputDir, outputRelPath.c_str(), outputPath) &&
           unlink(outputPath.c_str()) == 0)
        {
            kisBuilderRemoveEmptyDirs(outputDir, outputRelPath.c_str());
            result.m_nRemoved++;
            kisLog("kisBuilder: removed %s", outputRelPath.c_str());
        }
    }

    if(!kisBuilderSaveManifest(manifestPath.c_str(), platform.m_name, manifest))
    {
        kisLogError("kisBuilder: cannot write %s", manifestPath.c_str());
        result.m_nFailed++;
    }

    return result;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisBuilderResult kisBuilderBuild(const kisBuilderParams& params)
{
    kisBuilderResult result;

    if(params.m_sourceDir == nullptr || params.m_outputDir == nullptr || params.m_platform == nullptr)
    {
        kisLogError("kisBuilder: source folder, output folder and platform are required");
        result.m_nFailed = 1;
        return result;
    }

    char sourceDir[PATH_MAX];
    struct stat info;
    if(realpath(params.m_sourceDir, sourceDir) == nullptr || stat(sourceDir, &info) != 0 || !S_ISDIR(info.st_mode))
    {
        kisLogError("kisBuilder: source folder %s does not exist", params.m_sourceDir);
        result.m_nFailed = 1;
        return result;
    }

    char outputDir[PATH_MAX];
    if(!kisBuilderMakeDirs(params.m_outputDir) || realpath(params.m_outputDir, outputDir) == nullptr)
    {
        kisLogError("kisBuilder: cannot create output folder %s: %s", params.m_outputDir, strerror(errno));
        result.m_nFailed = 1;
        return result;
    }

    // Too big for the stack.
    kisBuilderManifest* previousManifest = KIS_NEW(kisMemTag::Core, "kisBuilder.previousManifest") kisBuilderManifest();
    kisBuilderManifest* manifest = KIS_NEW(kisMemTag::Core, "kisBuilder.manifest") kisBuilderManifest();

    result = kisBuilderBuildInto(*params.m_platform, sourceDir, outputDir, params.m_bForce, *previousManifest, *manifest);

    KIS_DELETE(manifest);
    KIS_DELETE(previousManifest);

    kisLog("kisBuilder: %s: %u built, %u up to date, %u removed, %u failed",
           params.m_platform->m_name, result.m_nBuilt, result.m_nUpToDate, result.m_nRemoved, result.m_nFailed);

    return result;
}
