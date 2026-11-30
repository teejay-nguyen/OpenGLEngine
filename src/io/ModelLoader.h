#pragma once

#include "graphics/ModelData.h"

#include <filesystem>
#include <optional>
#include <string>

// Picks a loader from the file extension (.obj, .stl; case-insensitive).
namespace ModelLoader
{
    bool IsSupported(const std::filesystem::path& path);

    // Returns std::nullopt and sets `error` on failure.
    std::optional<ModelData> Load(const std::filesystem::path& path, std::string& error);
}
