#pragma once

#include "kisBuilder/kisBuilder.h"

#include <kisCore/kisArray.h>
#include <kisCore/kisFile.h>
#include <kisCore/kisStringANSIStatic.h>

#include <limits.h>
#include <stdint.h>

// Absolute host paths can be longer than the runtime's kisFilePathString, which holds paths relative
// to the data folder.
typedef kisStringANSIStatic<PATH_MAX> kisBuilderPathString;
typedef kisStringANSIStatic<512> kisBuilderErrorString;

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisBuilderContext
{
    const kisBuilderPlatformProfile* m_platform;
    kisBuilderPathString m_sourceDir;
};

//--------------------------------------------------------------------------
// Builds one source asset. sourceRelPath is relative to the source folder and uses '/' separators.
// Returns the output file's bytes, or false with a message in error_out.
//--------------------------------------------------------------------------
typedef bool (*kisBuilderProcessFunc)(const kisBuilderContext& context, const char* sourceRelPath,
                                      kisArray<uint8_t>& output_out, kisBuilderErrorString& error_out);

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static const uint32_t k_kisBuilderMaxExtensions = 4;

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisBuilderProcessor
{
    const char* m_name;
    // Bump when the processor's output changes for the same input: every asset it built is rebuilt.
    uint32_t m_version;
    const char* m_sourceExtensions[k_kisBuilderMaxExtensions];  // Lower case, with the dot; unused slots are nullptr.
    const char* m_outputExtension;                              // With the dot; nullptr keeps the source extension.
    kisBuilderProcessFunc m_process;
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisBuilderProcessMesh(const kisBuilderContext& context, const char* sourceRelPath,
                           kisArray<uint8_t>& output_out, kisBuilderErrorString& error_out);

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisBuilderProcessTexture(const kisBuilderContext& context, const char* sourceRelPath,
                              kisArray<uint8_t>& output_out, kisBuilderErrorString& error_out);

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisBuilderProcessCopy(const kisBuilderContext& context, const char* sourceRelPath,
                           kisArray<uint8_t>& output_out, kisBuilderErrorString& error_out);

//--------------------------------------------------------------------------
// Reads a whole file into bytes_out.
//--------------------------------------------------------------------------
bool kisBuilderReadFile(const char* path, kisArray<uint8_t>& bytes_out);

//--------------------------------------------------------------------------
// Sets path_out to a/b, or to b when a is empty. Returns false if the result does not fit.
//--------------------------------------------------------------------------
template<size_t Size>
bool kisBuilderPathJoin(const char* a, const char* b, kisStringANSIStatic<Size>& path_out)
{
    path_out.clear();
    if(a[0] == '\0')
    {
        path_out.concat("%s", b);
    }
    else
    {
        path_out.concat("%s/%s", a, b);
    }
    return path_out.len() == (a[0] == '\0' ? 0 : strlen(a) + 1) + strlen(b);
}
