#include "MtlLoader.h"

#include "ParseUtils.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <iostream>
#include <set>
#include <system_error>

namespace
{
    using namespace ParseUtils;

    // Texture map options and how many values follow each. -o / -s / -t take 1 to 3.
    int OptionArgumentCount(std::string_view option, bool& variable)
    {
        variable = false;

        if (option == "-o" || option == "-s" || option == "-t")
        {
            variable = true;
            return 3;
        }

        if (option == "-mm")
            return 2;

        if (option == "-blendu" || option == "-blendv" || option == "-bm" || option == "-boost" ||
            option == "-cc" || option == "-clamp" || option == "-imfchan" || option == "-texres" ||
            option == "-type")
            return 1;

        return 0;
    }

    class Parser
    {
    public:
        Parser(const std::string& name, const std::filesystem::path& baseDirectory)
            : m_Name(name), m_BaseDirectory(baseDirectory)
        {
        }

        std::vector<MtlLoader::MaterialDefinition> Run(std::string_view text)
        {
            std::size_t start = 0;

            while (start < text.size())
            {
                std::size_t end = text.find('\n', start);

                if (end == std::string_view::npos)
                {
                    end = text.size();
                }

                std::string_view line = TrimRight(text.substr(start, end - start));
                start = end + 1;
                ++m_LineNumber;

                ParseLine(line);
            }

            Finish();
            return std::move(m_Materials);
        }

    private:
        void ParseLine(std::string_view line)
        {
            if (const std::size_t hash = line.find('#'); hash != std::string_view::npos)
            {
                line = TrimRight(line.substr(0, hash));
            }

            std::string_view rest = line;
            const std::string_view keyword = NextToken(rest);

            if (keyword.empty())
                return;

            if (keyword == "newmtl")
            {
                Finish();
                SkipSpace(rest);

                MtlLoader::MaterialDefinition definition;
                definition.material.name = rest.empty() ? "Default" : std::string(rest);
                m_Materials.push_back(std::move(definition));
                m_Illum = -1;
                return;
            }

            if (m_Materials.empty())
            {
                WarnOnce("before-newmtl", "'" + std::string(keyword) + "' before any newmtl ignored");
                return;
            }

            MtlLoader::MaterialDefinition& current = m_Materials.back();
            Material& material = current.material;

            if (keyword == "Kd")
            {
                float rgb[3] {};
                const int count = ParseFloats(rest, rgb, 3);

                if (count == 1)
                    material.baseColor = glm::vec3(rgb[0]); // "Kd 0.8" = grey
                else if (count == 3)
                    material.baseColor = glm::clamp(glm::vec3(rgb[0], rgb[1], rgb[2]), 0.0f, 1.0f);
                else
                    Warn("Kd needs 1 or 3 numbers");

                return;
            }

            if (keyword == "Ks")
            {
                float rgb[3] {};
                const int count = ParseFloats(rest, rgb, 3);

                if (count == 1 || count == 3)
                {
                    const float strongest = (count == 1) ? rgb[0] : std::max({ rgb[0], rgb[1], rgb[2] });
                    material.specularStrength = std::clamp(strongest, 0.0f, 1.0f);
                }
                else
                {
                    Warn("Ks needs 1 or 3 numbers");
                }

                return;
            }

            if (keyword == "Ns")
            {
                float exponent = 0.0f;

                if (ParseFloats(rest, &exponent, 1) == 1)
                    material.shininess = std::clamp(exponent, 1.0f, 1000.0f); // pow(x, 0) would light everything
                else
                    Warn("Ns needs a number");

                return;
            }

            if (keyword == "illum")
            {
                int model = 0;

                if (ParseInt(NextToken(rest), model))
                    m_Illum = model;

                return;
            }

            if (keyword == "d" || keyword == "Tr")
            {
                float value = 1.0f;
                std::string_view values = rest;

                // "d -halo 0.5" is a rare variant
                if (NextToken(values) == "-halo")
                    rest = values;

                if (ParseFloats(rest, &value, 1) == 1)
                {
                    const float opacity = (keyword == "d") ? value : 1.0f - value;

                    if (opacity < 0.999f)
                        WarnOnce("transparency", "transparency (d / Tr) not supported yet; drawn opaque");
                }

                return;
            }

            if (keyword == "map_Kd")
            {
                const std::string_view file = SkipMapOptions(rest);

                if (file.empty())
                    Warn("map_Kd without a file name");
                else
                    current.diffuseMap = MtlLoader::ResolveTexturePath(file, m_BaseDirectory);

                return;
            }

            // no visible effect with this lighting model
            if (keyword == "Ka" || keyword == "Ke" || keyword == "Ni" || keyword == "Tf")
                return;

            if (keyword.starts_with("map_") || keyword == "bump" || keyword == "disp" ||
                keyword == "decal" || keyword == "refl" || keyword == "norm")
            {
                WarnOnce(std::string(keyword), "'" + std::string(keyword) + "' textures not supported yet; ignored");
                return;
            }

            WarnOnce(std::string(keyword), "unsupported statement '" + std::string(keyword) + "' ignored");
        }

        // Skips "-option values..." before a texture's file name. The file name is
        // the rest of the line, so names containing spaces work.
        std::string_view SkipMapOptions(std::string_view rest)
        {
            while (true)
            {
                SkipSpace(rest);

                if (rest.empty() || rest.front() != '-')
                    return TrimRight(rest);

                std::string_view afterOption = rest;
                const std::string_view option = NextToken(afterOption);

                bool variable = false;
                const int count = OptionArgumentCount(option, variable);

                if (count == 0)
                    return TrimRight(rest); // not an option: a file name starting with '-'

                WarnOnce("map-options", "texture option '" + std::string(option) + "' ignored");
                rest = afterOption;

                for (int i = 0; i < count; ++i)
                {
                    std::string_view next = rest;
                    const std::string_view token = NextToken(next);
                    float number = 0.0f;

                    // variable-length lists end at the first non-number
                    if (variable && i > 0 && !ParseFloat(token, number))
                        break;

                    rest = next;
                }
            }
        }

        // applies settings that depend on several statements of the finished material
        void Finish()
        {
            // illum 0 = color only, 1 = color + ambient: neither has highlights
            if (!m_Materials.empty() && (m_Illum == 0 || m_Illum == 1))
            {
                m_Materials.back().material.specularStrength = 0.0f;
            }
        }

        void Warn(const std::string& message) const
        {
            std::cerr << "MTL warning (" << m_Name << ":" << m_LineNumber << "): " << message << std::endl;
        }

        void WarnOnce(const std::string& key, const std::string& message)
        {
            if (m_Warned.insert(key).second)
            {
                Warn(message);
            }
        }

    private:
        const std::string& m_Name;
        const std::filesystem::path& m_BaseDirectory;

        std::vector<MtlLoader::MaterialDefinition> m_Materials;

        int m_LineNumber = 0;
        int m_Illum = -1; // of the current material; -1 = not given
        std::set<std::string> m_Warned;
    };

    std::filesystem::path PathFromUtf8(std::string_view text)
    {
        return std::filesystem::path(std::u8string(text.begin(), text.end()));
    }
}

namespace MtlLoader
{
    std::vector<MaterialDefinition> Parse(std::string_view text, const std::string& name,
        const std::filesystem::path& baseDirectory)
    {
        Parser parser(name, baseDirectory);
        return parser.Run(text);
    }

    std::optional<std::vector<MaterialDefinition>> Load(const std::filesystem::path& path, std::string& error)
    {
        std::string text;

        if (!ReadFile(path, text))
        {
            error = "could not open '" + path.string() + "'";
            return std::nullopt;
        }

        return Parse(text, path.filename().string(), path.parent_path());
    }

    std::filesystem::path ResolveTexturePath(std::string_view written, const std::filesystem::path& baseDirectory)
    {
        // '\' is a separator only on Windows; exporters on Windows write it anyway
        std::string normalized(written);
        std::replace(normalized.begin(), normalized.end(), '\\', '/');

        const std::filesystem::path asWritten = baseDirectory / PathFromUtf8(normalized);
        std::error_code error;

        if (std::filesystem::is_regular_file(asWritten, error))
            return asWritten;

        const std::filesystem::path besideLibrary = baseDirectory / PathFromUtf8(normalized).filename();

        if (std::filesystem::is_regular_file(besideLibrary, error))
            return besideLibrary;

        return asWritten;
    }
}
