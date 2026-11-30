#pragma once

#include "Vertex.h"

#include <cstdint>
#include <vector>

// Geometry on the CPU side: what a generator or file loader produces,
// before it is uploaded to the GPU as a Mesh.
// An empty index list means the vertices are drawn in order (non-indexed).
struct MeshData
{
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
};
