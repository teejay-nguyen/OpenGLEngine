#pragma once

#include "graphics/Material.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Hand-written parser for Wavefront .mtl material libraries (referenced by
// "mtllib" in an OBJ file).
//
// Supported:
//   newmtl name        starts a material
//   Kd r g b           diffuse color -> base color (linear, as Blender and most
//                      exporters write it)
//   Ks r g b           specular color -> specular strength (its largest component)
//   Ns exponent        specular exponent -> shininess (clamped to 1..1000)
//   illum 0 | 1        lighting models without highlights -> specular strength 0
//   map_Kd [options] file
//                      diffuse texture; multiplied with Kd as the format specifies
//
// Silently ignored (no effect in this renderer): Ka, Ke, Ni, Tf, other illum values.
// Ignored with a warning: transparency (d < 1, Tr > 0), other maps (bump, map_Ks,
// normal maps, PBR extensions), and map options such as -s / -o / -clamp.
//
// A broken line never fails the whole library: it is reported and skipped, so a
// model still loads with whatever materials could be read.
namespace MtlLoader
{
    struct MaterialDefinition
    {
        Material material; // baseColorTexture stays -1: images are loaded by the caller

        // map_Kd resolved against the .mtl file's folder (empty = no texture).
        // May not exist; the caller reports that when loading it.
        std::filesystem::path diffuseMap;
    };

    // Parses library text. Texture paths are resolved against `baseDirectory`.
    std::vector<MaterialDefinition> Parse(std::string_view text, const std::string& name,
        const std::filesystem::path& baseDirectory);

    // Reads and parses a .mtl file. Returns std::nullopt and sets `error` only if
    // the file cannot be read.
    std::optional<std::vector<MaterialDefinition>> Load(const std::filesystem::path& path, std::string& error);

    // Finds a texture referenced by a material file. Exporters often write paths
    // from the author's machine ("C:\Users\artist\wood.png") or with backslashes, so:
    //   1. the path as written (relative to baseDirectory), with \ treated as /
    //   2. just the file name, next to the .mtl file
    // Returns the first that exists, or (1) if none does.
    std::filesystem::path ResolveTexturePath(std::string_view written, const std::filesystem::path& baseDirectory);
}
