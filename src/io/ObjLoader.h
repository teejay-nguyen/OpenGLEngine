#pragma once

#include "graphics/ModelData.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

// Hand-written Wavefront OBJ parser.
//
// Supported:
//   v  x y z [w] | v x y z r g b   positions (optional vertex colors, treated as sRGB)
//   vt u [v [w]]                   texture coordinates
//   vn x y z                       normals
//   f  v | v/vt | v//vn | v/vt/vn  faces with 3+ corners (fan-triangulated),
//                                  1-based or negative (relative) indices
//   usemtl name                    one submesh per material
//   mtllib file [file...]          material libraries (see MtlLoader), looked up
//                                  next to the .obj; their map_Kd textures are
//                                  decoded into ModelData::images
//   s  off | 0 | N                 smoothing groups for generated normals
//   \ at end of line               line continuation
//
// Ignored with a warning: l / p (lines and points), and any other unknown statement.
// A missing .mtl file, material or texture is a warning, not an error: the model
// loads with plain colors in its place.
//
// Faces without normals get generated ones: flat for "s off", otherwise smooth
// within the smoothing group (no "s" statement = smooth).
namespace ObjLoader
{
    // Reads and parses a file. The model is named after the file.
    // Returns std::nullopt and sets `error` on failure; warnings go to stderr.
    std::optional<ModelData> Load(const std::filesystem::path& path, std::string& error);

    // Parses OBJ text already in memory. `name` is used for the model and messages.
    // Material libraries are read from `baseDirectory`; without one, mtllib is ignored.
    std::optional<ModelData> Parse(std::string_view text, const std::string& name, std::string& error,
        const std::optional<std::filesystem::path>& baseDirectory = std::nullopt);
}
