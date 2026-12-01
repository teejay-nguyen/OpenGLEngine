#pragma once

#include "graphics/Material.h"
#include "graphics/Mesh.h"
#include "graphics/ModelData.h"
#include "graphics/Texture.h"
#include "math/AABB.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// A model on the GPU: one or more meshes, each drawn with one of the model's
// materials, the materials' textures, and the bounding box in object space.
// Move-only (it owns Meshes and Textures).
class Model
{
public:
    struct Submesh
    {
        Mesh mesh;
        std::uint32_t materialIndex = 0;
    };

    // Uploads CPU-side model data (meshes and textures). Computes bounds from the
    // vertex positions. Guarantees at least one material; invalid material indices
    // fall back to 0, invalid texture indices to "no texture".
    bool Create(const ModelData& data);

    const std::string& GetName() const { return m_Name; }

    const std::vector<Submesh>& GetSubmeshes() const { return m_Submeshes; }
    const Material& GetMaterial(std::uint32_t index) const;

    // nullptr for -1 (no texture) or an index out of range
    const Texture* GetTexture(int index) const;
    std::size_t GetTextureCount() const { return m_Textures.size(); }

    // bounds in object space (before the scene object's transform)
    const AABB& GetBounds() const { return m_Bounds; }

    // the up axis the source file was authored with
    UpAxis GetUpAxis() const { return m_UpAxis; }

    std::size_t GetVertexCount() const { return m_VertexCount; }
    std::size_t GetTriangleCount() const { return m_TriangleCount; }

private:
    std::string m_Name;

    std::vector<Submesh> m_Submeshes;
    std::vector<Material> m_Materials;
    std::vector<Texture> m_Textures;

    AABB m_Bounds;
    UpAxis m_UpAxis = UpAxis::Y;

    std::size_t m_VertexCount = 0;
    std::size_t m_TriangleCount = 0;
};
