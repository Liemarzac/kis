// kisBuild: command-line front end of kisBuilder.
//
//   kisBuild --source <data folder> --output <built data folder> --platform <macosx|iphoneos|iphonesimulator> [--force]
//
// Exits with 0 when every asset built or was up to date, 1 when an asset failed, 2 on bad arguments.

#include <kisBuilder/kisBuilder.h>
#include <kisCore/kisMem.h>

#include <cstdio>
#include <cstring>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static void kisBuildPrintUsage()
{
    fprintf(stderr, "usage: kisBuild --source <dir> --output <dir> --platform <macosx|iphoneos|iphonesimulator> [--force]\n");
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
int main(int argc, const char* argv[])
{
    kisBuilderParams params;
    const char* platformName = nullptr;

    for(int i = 1; i < argc; ++i)
    {
        const bool bHasValue = i + 1 < argc;
        if(strcmp(argv[i], "--source") == 0 && bHasValue)
        {
            params.m_sourceDir = argv[++i];
        }
        else if(strcmp(argv[i], "--output") == 0 && bHasValue)
        {
            params.m_outputDir = argv[++i];
        }
        else if(strcmp(argv[i], "--platform") == 0 && bHasValue)
        {
            platformName = argv[++i];
        }
        else if(strcmp(argv[i], "--force") == 0)
        {
            params.m_bForce = true;
        }
        else
        {
            fprintf(stderr, "kisBuild: unexpected argument %s\n", argv[i]);
            kisBuildPrintUsage();
            return 2;
        }
    }

    params.m_platform = kisBuilderFindPlatform(platformName);
    if(params.m_sourceDir == nullptr || params.m_outputDir == nullptr || params.m_platform == nullptr)
    {
        if(platformName != nullptr && params.m_platform == nullptr)
        {
            fprintf(stderr, "kisBuild: unknown platform %s\n", platformName);
        }
        kisBuildPrintUsage();
        return 2;
    }

    // The builder allocates through kisMem. Ending the scope asserts that it freed everything.
    kisMemInit();
    kisMemThreadInit();
    KIS_MEM_SCOPE_BEGIN(kisMemTag::Core);

    const bool bSucceeded = kisBuilderBuild(params).succeeded();

    KIS_MEM_SCOPE_END(kisMemTag::Core);
    kisMemThreadShutdown();
    kisMemShutdown();

    return bSucceeded ? 0 : 1;
}
