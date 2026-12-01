#pragma once

#include "graphics/ImageData.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

// Decodes PNG, JPEG, TGA and BMP images (via stb_image) into 8-bit RGBA,
// bottom row first. Unlike the model formats this is not hand-written:
// PNG needs a full zlib decompressor and JPEG a Huffman + DCT decoder.
namespace ImageLoader
{
    // Returns std::nullopt and sets `error` on failure.
    std::optional<ImageData> Load(const std::filesystem::path& path, std::string& error);

    // Decodes an image file already in memory. `name` is used for messages.
    std::optional<ImageData> Decode(std::string_view bytes, const std::string& name, std::string& error);
}
