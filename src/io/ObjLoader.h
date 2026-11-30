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
//   s  off | 0 | N                 smoothing groups for generated normals
//   \ at end of line               line continuation
//
// Ignored with a warning: mtllib (materials come with the texture milestone),
// l / p (lines and points), and any other unknown statement.
//
// Faces without normals get generated ones: flat for "s off", otherwise smooth
// within the smoothing group (no "s" statement = smooth).
namespace ObjLoader
{
    // Reads and parses a file. The model is named after the file.
    // Returns std::nullopt and sets `error` on failure; warnings go to stderr.
    std::optional<ModelData> Load(const std::filesystem::path& path, std::string& error);

    // Parses OBJ text already in memory. `name` is used for the model and messages.
    std::optional<ModelData> Parse(std::string_view text, const std::string& name, std::string& error);
}
