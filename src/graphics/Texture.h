#pragma once

#include "ImageData.h"

// A 2D texture on the GPU, with mipmaps. Move-only (owns a GL handle).
class Texture
{
public:
    // Color textures (base color / albedo) hold sRGB-encoded values, which the GPU
    // decodes to linear when sampling. Data textures (normal maps, roughness) are linear.
    enum class ColorSpace
    {
        Srgb,
        Linear
    };

    Texture() = default;
    ~Texture();

    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    Texture(Texture&& other) noexcept;
    Texture& operator=(Texture&& other) noexcept;

    bool Create(const ImageData& image, ColorSpace colorSpace = ColorSpace::Srgb);

    // binds to a texture unit (the number a sampler uniform is set to)
    void Bind(unsigned int unit) const;

    int GetWidth() const { return m_Width; }
    int GetHeight() const { return m_Height; }
    bool HasTransparency() const { return m_HasTransparency; }

private:
    void Release();

private:
    unsigned int m_ID = 0;
    int m_Width = 0;
    int m_Height = 0;
    bool m_HasTransparency = false;
};
