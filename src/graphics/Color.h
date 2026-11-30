#pragma once

#include <glm/gtc/color_space.hpp>
#include <glm/vec3.hpp>

// Colors are *authored* in sRGB (what color pickers, hex codes and OBJ .mtl
// files use) but lighting math must happen in linear space. Convert on input;
// the sRGB framebuffer converts back on output.
inline glm::vec3 SrgbToLinear(const glm::vec3& srgb)
{
    return glm::convertSRGBToLinear(srgb);
}
