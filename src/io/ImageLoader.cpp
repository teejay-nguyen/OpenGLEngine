#include "ImageLoader.h"

#include "ParseUtils.h"

// stb_image is a single header: exactly one .cpp defines the implementation.
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_TGA
#define STBI_ONLY_BMP
#define STBI_FAILURE_USERMSG
#include <stb_image.h>

#include <climits>
#include <cstring>

namespace ImageLoader
{
    std::optional<ImageData> Decode(std::string_view bytes, const std::string& name, std::string& error)
    {
        if (bytes.size() > static_cast<std::size_t>(INT_MAX))
        {
            error = name + ": file too large";
            return std::nullopt;
        }

        int width = 0;
        int height = 0;
        int channelsInFile = 0;

        // Always ask for 4 channels: grey, grey + alpha and RGB are expanded, so the
        // GPU upload only ever deals with one pixel format.
        stbi_uc* pixels = stbi_load_from_memory(
            reinterpret_cast<const stbi_uc*>(bytes.data()), static_cast<int>(bytes.size()),
            &width, &height, &channelsInFile, 4);

        if (!pixels)
        {
            error = name + ": " + stbi_failure_reason();
            return std::nullopt;
        }

        ImageData image;
        image.name = name;
        image.width = width;
        image.height = height;
        image.pixels.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);

        // Image files store the top row first; OpenGL and UV v = 0 start at the
        // bottom. Flip once while copying, rather than flipping every UV.
        const std::size_t rowBytes = static_cast<std::size_t>(width) * 4;

        for (int y = 0; y < height; ++y)
        {
            std::memcpy(image.pixels.data() + static_cast<std::size_t>(height - 1 - y) * rowBytes,
                        pixels + static_cast<std::size_t>(y) * rowBytes, rowBytes);
        }

        stbi_image_free(pixels);

        // only images with an alpha channel can have see-through pixels
        if (channelsInFile == 2 || channelsInFile == 4)
        {
            for (std::size_t i = 3; i < image.pixels.size(); i += 4)
            {
                if (image.pixels[i] < 255)
                {
                    image.hasTransparency = true;
                    break;
                }
            }
        }

        return image;
    }

    std::optional<ImageData> Load(const std::filesystem::path& path, std::string& error)
    {
        // Read the bytes ourselves: stbi_load uses fopen, which cannot open
        // non-ASCII paths on Windows.
        std::string bytes;

        if (!ParseUtils::ReadFile(path, bytes))
        {
            error = "could not open '" + path.string() + "'";
            return std::nullopt;
        }

        return Decode(bytes, path.filename().string(), error);
    }
}
