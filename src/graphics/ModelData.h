#pragma once

#include "ImageData.h"
#include "Material.h"
#include "MeshData.h"

#include "math/UpAxis.h"

#include <cstdint>
#include <string>
#include <vector>

// One piece of a model that is drawn with a single material
// (e.g. an OBJ "usemtl" group).
struct SubmeshData
{
    MeshData mesh;
    std::uint32_t materialIndex = 0; // index into ModelData::materials
};

// A whole model on the CPU side: what a file loader (OBJ, STL) produces.
// Contains no OpenGL objects (images are already decoded but not uploaded),
// so it can be built and inspected without a GL context (and later, on a
// background thread).
struct ModelData
{
    std::string name;
    std::vector<SubmeshData> submeshes;
    std::vector<Material> materials;

    // decoded textures, referenced by Material::baseColorTexture
    std::vector<ImageData> images;

    // the file format's convention; objects placed from this model start with it
    UpAxis upAxis = UpAxis::Y;
};
