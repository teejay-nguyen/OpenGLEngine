#include "ModelLoader.h"

#include "ObjLoader.h"
#include "StlLoader.h"

#include <cctype>

namespace
{
    std::string LowerExtension(const std::filesystem::path& path)
    {
        std::string extension = path.extension().string();

        for (char& c : extension)
        {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }

        return extension;
    }
}

namespace ModelLoader
{
    bool IsSupported(const std::filesystem::path& path)
    {
        const std::string extension = LowerExtension(path);
        return extension == ".obj" || extension == ".stl";
    }

    std::optional<ModelData> Load(const std::filesystem::path& path, std::string& error)
    {
        const std::string extension = LowerExtension(path);

        if (extension == ".obj")
            return ObjLoader::Load(path, error);

        if (extension == ".stl")
            return StlLoader::Load(path, error);

        error = "unsupported file type '" + path.extension().string() + "' (" + path.string() + ")";
        return std::nullopt;
    }
}
