#include "Texture.h"

#include <glad/glad.h>

#include <algorithm>
#include <bit>
#include <iostream>
#include <utility>

Texture::~Texture()
{
    Release();
}

Texture::Texture(Texture&& other) noexcept
    : m_ID(std::exchange(other.m_ID, 0)),
      m_Width(other.m_Width),
      m_Height(other.m_Height),
      m_HasTransparency(other.m_HasTransparency)
{
}

Texture& Texture::operator=(Texture&& other) noexcept
{
    if (this != &other)
    {
        Release();
        m_ID = std::exchange(other.m_ID, 0);
        m_Width = other.m_Width;
        m_Height = other.m_Height;
        m_HasTransparency = other.m_HasTransparency;
    }

    return *this;
}

void Texture::Release()
{
    if (m_ID)
    {
        glDeleteTextures(1, &m_ID);
        m_ID = 0;
    }
}

bool Texture::Create(const ImageData& image, ColorSpace colorSpace)
{
    if (!image.IsValid())
    {
        std::cerr << "Texture '" << image.name << "': invalid image data" << std::endl;
        return false;
    }

    Release();

    // Direct state access (GL 4.5+): the texture is configured through its handle,
    // so nothing has to be bound and no other binding is disturbed.
    glCreateTextures(GL_TEXTURE_2D, 1, &m_ID);

    // a full mip chain down to 1x1: floor(log2(largest side)) + 1 levels
    const unsigned int largest = static_cast<unsigned int>(std::max(image.width, image.height));
    const int levels = static_cast<int>(std::bit_width(largest));

    // Immutable storage for every level at once. SRGB8_ALPHA8 makes the hardware
    // convert sRGB -> linear when sampling (and filter in linear space), so the
    // shader receives linear values like every other color in the engine.
    const GLenum internalFormat = (colorSpace == ColorSpace::Srgb) ? GL_SRGB8_ALPHA8 : GL_RGBA8;
    glTextureStorage2D(m_ID, levels, internalFormat, image.width, image.height);

    // RGBA8 rows are always a multiple of 4 bytes, matching the default unpack alignment
    glTextureSubImage2D(m_ID, 0, 0, 0, image.width, image.height,
                        GL_RGBA, GL_UNSIGNED_BYTE, image.pixels.data());

    // Mipmaps: pre-shrunk copies, so a texture seen from far away is averaged
    // instead of skipping texels (which shimmers and shows moire patterns).
    glGenerateTextureMipmap(m_ID);

    glTextureParameteri(m_ID, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTextureParameteri(m_ID, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTextureParameteri(m_ID, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); // trilinear
    glTextureParameteri(m_ID, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // Anisotropic filtering (core since GL 4.6): keeps textures sharp on surfaces
    // seen at grazing angles, where plain mipmapping turns them to mush.
    float maxAnisotropy = 1.0f;
    glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &maxAnisotropy);
    glTextureParameterf(m_ID, GL_TEXTURE_MAX_ANISOTROPY, std::min(8.0f, maxAnisotropy));

    m_Width = image.width;
    m_Height = image.height;
    m_HasTransparency = image.hasTransparency;

    return true;
}

void Texture::Bind(unsigned int unit) const
{
    glBindTextureUnit(unit, m_ID);
}
