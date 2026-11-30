#include "Model.h"

#include <iostream>
#include <utility>

bool Model::Create(const ModelData& data)
{
    std::vector<Submesh> submeshes;
    submeshes.reserve(data.submeshes.size());

    std::vector<Material> materials = data.materials;

    // every submesh must resolve to some material
    if (materials.empty())
    {
        materials.emplace_back();
    }

    AABB bounds;
    std::size_t vertexCount = 0;
    std::size_t triangleCount = 0;

    for (const SubmeshData& submeshData : data.submeshes)
    {
        const MeshData& meshData = submeshData.mesh;

        // skip empty groups (e.g. an OBJ "usemtl" with no faces after it)
        if (meshData.vertices.empty())
        {
            continue;
        }

        Submesh submesh;

        if (!submesh.mesh.Create(meshData))
        {
            std::cerr << "Model '" << data.name << "': failed to create a submesh" << std::endl;
            return false;
        }

        submesh.materialIndex = submeshData.materialIndex;

        if (submesh.materialIndex >= materials.size())
        {
            std::cerr << "Model '" << data.name << "': material index "
                      << submesh.materialIndex << " out of range, using 0" << std::endl;
            submesh.materialIndex = 0;
        }

        // bounds come from the CPU copy: no need to read anything back from the GPU
        for (const Vertex& vertex : meshData.vertices)
        {
            bounds.Expand(vertex.position);
        }

        vertexCount += meshData.vertices.size();
        triangleCount += meshData.indices.empty()
            ? meshData.vertices.size() / 3
            : meshData.indices.size() / 3;

        submeshes.push_back(std::move(submesh));
    }

    if (submeshes.empty())
    {
        std::cerr << "Model '" << data.name << "' has no geometry" << std::endl;
        return false;
    }

    // commit only once everything succeeded
    m_Name = data.name;
    m_Submeshes = std::move(submeshes);
    m_Materials = std::move(materials);
    m_Bounds = bounds;
    m_UpAxis = data.upAxis;
    m_VertexCount = vertexCount;
    m_TriangleCount = triangleCount;

    return true;
}

const Material& Model::GetMaterial(std::uint32_t index) const
{
    return index < m_Materials.size() ? m_Materials[index] : m_Materials.front();
}
