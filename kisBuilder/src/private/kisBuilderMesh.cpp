#include "kisBuilderPrivate.h"

#include <kisCore/kisMeshFile.h>
#include <kisGraphics/kisGraphicsShared.h>

#include <assimp/cimport.h>        // Plain-C interface
#include <assimp/scene.h>          // Output data structure
#include <assimp/postprocess.h>    // Post processing flags

#include <float.h>
#include <limits.h>
#include <string.h>
#include <unistd.h>

typedef kisVertex_XYZ_UV_Color_Normal_Tangent_Bitangent kisBuilderVertex;

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static size_t kisBuilderAlign(size_t value)
{
    return (value + k_kisMeshFileDataAlignment - 1) & ~(size_t)(k_kisMeshFileDataAlignment - 1);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static void kisBuilderAlignOutput(kisArray<uint8_t>& output)
{
    output.resize((uint32_t)kisBuilderAlign(output.num()));
}

//--------------------------------------------------------------------------
// Sets path_out to texturePath taken relative to the folder dir, with "." and ".." segments resolved
// and '\\' turned into '/'. An absolute texturePath is kept as it is.
//--------------------------------------------------------------------------
static void kisBuilderResolveTexturePath(const char* dir, const char* texturePath, kisFilePathString& path_out)
{
    kisBuilderPathString joined;
    if(texturePath[0] == '/')
    {
        joined.concat("%s", texturePath);
    }
    else
    {
        kisBuilderPathJoin(dir, texturePath, joined);
    }

    char resolved[PATH_MAX];
    size_t nResolved = 0;
    const char* segment = joined.c_str();
    if(*segment == '/')
    {
        resolved[nResolved++] = '/';
    }

    while(*segment != '\0')
    {
        size_t length = 0;
        while(segment[length] != '\0' && segment[length] != '/' && segment[length] != '\\')
        {
            length++;
        }

        if(length == 2 && segment[0] == '.' && segment[1] == '.')
        {
            // Drop the last segment written.
            while(nResolved > 0 && resolved[nResolved - 1] == '/')
            {
                nResolved--;
            }
            while(nResolved > 0 && resolved[nResolved - 1] != '/')
            {
                nResolved--;
            }
        }
        else if(length > 0 && !(length == 1 && segment[0] == '.'))
        {
            if(nResolved > 0 && resolved[nResolved - 1] != '/')
            {
                resolved[nResolved++] = '/';
            }
            memcpy(resolved + nResolved, segment, length);
            nResolved += length;
        }

        segment += length;
        if(*segment != '\0')
        {
            segment++;
        }
    }
    resolved[nResolved] = '\0';

    path_out.clear();
    path_out.concat("%s", resolved);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static bool kisBuilderConvertSubmesh(const kisBuilderContext& context, const aiScene* scene, const aiMesh* mesh, const char* sourceRelDir,
                                     kisArray<uint8_t>& output, kisMeshFileSubmesh& desc, kisBuilderErrorString& error_out)
{
    memset(&desc, 0, sizeof(desc));

    for(int i = 0; i < 3; ++i)
    {
        desc.m_aabbMin[i] = FLT_MAX;
        desc.m_aabbMax[i] = -FLT_MAX;
    }

    const bool bHasUVs = mesh->HasTextureCoords(0);
    const bool bHasColor = mesh->HasVertexColors(0);
    const bool bHasTangentBitangent = mesh->HasTangentsAndBitangents();

    kisBuilderAlignOutput(output);
    desc.m_vertexOffset = output.num();
    output.reserve(output.num() + mesh->mNumVertices * sizeof(kisBuilderVertex));

    for(unsigned int iVertex = 0; iVertex < mesh->mNumVertices; ++iVertex)
    {
        const aiVector3D& pos = mesh->mVertices[iVertex];
        const aiVector3D normal = mesh->HasNormals() ? mesh->mNormals[iVertex] : aiVector3D(0.0f, 0.0f, 1.0f);
        kisBuilderVertex vertex;

        const float position[3] = { pos.x, pos.y, pos.z };
        for(int i = 0; i < 3; ++i)
        {
            vertex.m_position[i] = position[i];
            desc.m_aabbMin[i] = position[i] < desc.m_aabbMin[i] ? position[i] : desc.m_aabbMin[i];
            desc.m_aabbMax[i] = position[i] > desc.m_aabbMax[i] ? position[i] : desc.m_aabbMax[i];
        }

        if(bHasUVs)
        {
            // Source formats put V = 0 at the bottom of the image, the GPU at the top (the first row of a .ktex).
            vertex.m_uv[0] = mesh->mTextureCoords[0][iVertex].x;
            vertex.m_uv[1] = 1.0f - mesh->mTextureCoords[0][iVertex].y;
        }
        else
        {
            vertex.m_uv[0] = 0.0f;
            vertex.m_uv[1] = 0.0f;
        }

        if(bHasColor)
        {
            const aiColor4D& color = mesh->mColors[0][iVertex];
            vertex.m_color[0] = color.r;
            vertex.m_color[1] = color.g;
            vertex.m_color[2] = color.b;
        }
        else
        {
            vertex.m_color[0] = 1.0f;
            vertex.m_color[1] = 1.0f;
            vertex.m_color[2] = 1.0f;
        }

        vertex.m_normal[0] = normal.x;
        vertex.m_normal[1] = -normal.y;
        vertex.m_normal[2] = normal.z;

        if(bHasTangentBitangent)
        {
            const aiVector3D& tangent = mesh->mTangents[iVertex];
            const aiVector3D& bitangent = mesh->mBitangents[iVertex];
            vertex.m_tangent[0] = tangent.x;
            vertex.m_tangent[1] = tangent.y;
            vertex.m_tangent[2] = tangent.z;
            // The bitangent points along +V, which is flipped above.
            vertex.m_bitangent[0] = -bitangent.x;
            vertex.m_bitangent[1] = -bitangent.y;
            vertex.m_bitangent[2] = -bitangent.z;
        }
        else
        {
            vertex.m_tangent[0] = 0.0f;
            vertex.m_tangent[1] = 1.0f;
            vertex.m_tangent[2] = 0.0f;
            vertex.m_bitangent[0] = 0.0f;
            vertex.m_bitangent[1] = 1.0f;
            vertex.m_bitangent[2] = 0.0f;
        }

        output.add((const uint8_t*)&vertex, sizeof(vertex));
    }

    // 16-bit indices unless a vertex index does not fit.
    unsigned int maxIndex = 0;
    for(unsigned int iFace = 0; iFace < mesh->mNumFaces; ++iFace)
    {
        for(unsigned int iIndex = 0; iIndex < 3; ++iIndex)
        {
            maxIndex = mesh->mFaces[iFace].mIndices[iIndex] > maxIndex ? mesh->mFaces[iFace].mIndices[iIndex] : maxIndex;
        }
    }

    desc.m_indexType = maxIndex >= USHRT_MAX ? kisMeshFileIndexType::U32 : kisMeshFileIndexType::U16;
    desc.m_nVertices = mesh->mNumVertices;
    desc.m_nIndices = mesh->mNumFaces * 3;

    kisBuilderAlignOutput(output);
    desc.m_indexOffset = output.num();

    const uint32_t indexSize = (uint32_t)kisMeshFileIndexSize(desc.m_indexType);
    for(unsigned int iFace = 0; iFace < mesh->mNumFaces; ++iFace)
    {
        for(unsigned int iIndex = 0; iIndex < 3; ++iIndex)
        {
            const uint32_t index32 = mesh->mFaces[iFace].mIndices[iIndex];
            const uint16_t index16 = (uint16_t)index32;
            output.add(indexSize == sizeof(uint16_t) ? (const uint8_t*)&index16 : (const uint8_t*)&index32, indexSize);
        }
    }

    // Diffuse texture of the mesh's own material. Whatever file the material names, its source is the
    // .tga with the same name, and the mesh stores the path of the .ktex built from it, relative to the
    // data folder.
    if(mesh->mMaterialIndex < scene->mNumMaterials)
    {
        const aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];
        aiString texturePath;
        if(material->GetTextureCount(aiTextureType_DIFFUSE) > 0 &&
           material->GetTexture(aiTextureType_DIFFUSE, 0, &texturePath, NULL, NULL, NULL, NULL, NULL) == AI_SUCCESS)
        {
            kisFilePathString relPath;
            kisBuilderResolveTexturePath(sourceRelDir, texturePath.C_Str(), relPath);

            const char* lastSlash = strrchr(relPath.c_str(), '/');
            const char* dot = strrchr(lastSlash != nullptr ? lastSlash : relPath.c_str(), '.');
            const int stemLength = dot != nullptr ? (int)(dot - relPath.c_str()) : (int)relPath.len();

            kisFilePathString tgaRelPath;
            tgaRelPath.concat("%.*s.tga", stemLength, relPath.c_str());
            kisBuilderPathString tgaPath;
            if(relPath.c_str()[0] == '/' || !kisBuilderPathJoin(context.m_sourceDir.c_str(), tgaRelPath.c_str(), tgaPath) || access(tgaPath.c_str(), F_OK) != 0)
            {
                error_out.concat("texture %s has no source %s in the data folder", texturePath.C_Str(), tgaRelPath.c_str());
                return false;
            }

            snprintf(desc.m_diffuseTexture, sizeof(desc.m_diffuseTexture), "%.*s.ktex", stemLength, relPath.c_str());
        }
    }
    return true;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisBuilderProcessMesh(const kisBuilderContext& context, const char* sourceRelPath,
                           kisArray<uint8_t>& output_out, kisBuilderErrorString& error_out)
{
    kisBuilderPathString sourcePath;
    if(!kisBuilderPathJoin(context.m_sourceDir.c_str(), sourceRelPath, sourcePath))
    {
        error_out.concat("path too long");
        return false;
    }

    const aiScene* scene = aiImportFile(sourcePath.c_str(),
                                        aiProcess_CalcTangentSpace      |
                                        aiProcess_Triangulate           |
                                        aiProcess_JoinIdenticalVertices |
                                        aiProcess_SortByPType);
    if(scene == nullptr)
    {
        error_out.concat("%s", aiGetErrorString());
        return false;
    }

    // Points and lines are split out by aiProcess_SortByPType: only triangle meshes become submeshes.
    uint32_t nSubmeshes = 0;
    for(unsigned int iMesh = 0; iMesh < scene->mNumMeshes; ++iMesh)
    {
        const aiMesh* mesh = scene->mMeshes[iMesh];
        if((mesh->mPrimitiveTypes & aiPrimitiveType_TRIANGLE) != 0 && mesh->mNumFaces > 0)
        {
            nSubmeshes++;
        }
    }

    if(nSubmeshes == 0)
    {
        aiReleaseImport(scene);
        error_out.concat("no triangle mesh in file");
        return false;
    }

    kisFilePathString sourceRelDir;
    const char* lastSlash = strrchr(sourceRelPath, '/');
    if(lastSlash != nullptr)
    {
        sourceRelDir.concat("%.*s", (int)(lastSlash - sourceRelPath), sourceRelPath);
    }

    // Header and submesh table first; each submesh's entry is filled once its data is appended.
    kisMeshFileHeader header;
    header.m_magic = k_kisMeshFileMagic;
    header.m_version = k_kisMeshFileVersion;
    header.m_nSubmeshes = nSubmeshes;
    header.m_vertexStride = sizeof(kisBuilderVertex);

    output_out.resize(0);
    output_out.add((const uint8_t*)&header, sizeof(header));
    const uint32_t tableOffset = output_out.num();
    output_out.resize(tableOffset + nSubmeshes * sizeof(kisMeshFileSubmesh));

    uint32_t iSubmesh = 0;
    for(unsigned int iMesh = 0; iMesh < scene->mNumMeshes; ++iMesh)
    {
        const aiMesh* mesh = scene->mMeshes[iMesh];
        if((mesh->mPrimitiveTypes & aiPrimitiveType_TRIANGLE) == 0 || mesh->mNumFaces == 0)
        {
            continue;
        }

        kisMeshFileSubmesh desc;
        if(!kisBuilderConvertSubmesh(context, scene, mesh, sourceRelDir.c_str(), output_out, desc, error_out))
        {
            aiReleaseImport(scene);
            return false;
        }
        memcpy(output_out.dataPointer() + tableOffset + iSubmesh * sizeof(kisMeshFileSubmesh), &desc, sizeof(desc));
        iSubmesh++;
    }

    aiReleaseImport(scene);
    return true;
}
