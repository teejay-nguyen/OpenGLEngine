#pragma once

#include "graphics/ModelData.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

// Hand-written STL parser (binary and ASCII).
//
// STL is a "triangle soup": every facet stores its own three corner positions and
// nothing is shared, so the loader
//   1. welds corners with bit-identical positions into shared vertices,
//   2. computes normals from the winding (stored facet normals are often zero or wrong),
//      smoothing across edges flatter than the crease angle and keeping sharper ones hard,
//   3. emits one indexed submesh with a default material.
//
// Format detection: a binary file whose size matches its triangle count is binary even
// if its 80-byte header starts with "solid" (many CAD exporters do that); otherwise a
// file starting with "solid" is ASCII.
namespace StlLoader
{
    struct Options
    {
        // Edges between faces whose normals differ by more than this stay sharp.
        // 0 = fully faceted, 180 = fully smooth.
        float creaseAngleDegrees = 30.0f;
    };

    // Reads and parses a file. The model is named after the file.
    // Returns std::nullopt and sets `error` on failure; warnings go to stderr.
    std::optional<ModelData> Load(const std::filesystem::path& path, std::string& error,
        const Options& options = {});

    // Parses STL bytes already in memory. `name` is used for the model and messages.
    std::optional<ModelData> Parse(std::string_view bytes, const std::string& name, std::string& error,
        const Options& options = {});
}
