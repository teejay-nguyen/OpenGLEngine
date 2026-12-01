#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// A decoded image on the CPU, ready to upload as a texture.
// Always 8-bit RGBA (4 bytes per pixel), with the bottom row first: that is
// where OpenGL expects texture row 0 to be, and where UV v = 0 points.
struct ImageData
{
    std::string name; // file name, for messages

    int width = 0;
    int height = 0;

    // width * height * 4 bytes
    std::vector<std::uint8_t> pixels;

    // false if every pixel is fully opaque
    bool hasTransparency = false;

    bool IsValid() const
    {
        return width > 0 && height > 0 &&
               pixels.size() == static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4;
    }
};
