#include "ObjLoader.h"

#include "ImageLoader.h"
#include "MtlLoader.h"
#include "ParseUtils.h"

#include "graphics/Color.h"

#include <cstdint>
#include <iostream>
#include <map>
#include <set>
#include <system_error>
#include <unordered_map>
#include <vector>

namespace
{
    using namespace ParseUtils;

    // ------------------------------------------------------------------
    // Raw file contents (pass 1 output)
    // ------------------------------------------------------------------

    // One face corner: 0-based indices into the attribute arrays, -1 = absent.
    struct Corner
    {
        int position = -1;
        int texcoord = -1;
        int normal = -1;
    };

    struct Triangle
    {
        Corner corners[3];
        std::uint32_t material = 0;
        std::uint32_t smoothingGroup = 0; // 0 = flat
        std::uint32_t polygon = 0;        // source face, shared by its fan triangles
    };

    struct ObjData
    {
        std::vector<glm::vec3> positions;
        std::vector<glm::vec3> colors; // parallel to positions (white if not given)
        bool hasColors = false;

        std::vector<glm::vec2> texcoords;
        std::vector<glm::vec3> normals;

        std::vector<Triangle> triangles;
        std::uint32_t polygonCount = 0;

        std::vector<Material> materials;

        // "mtllib" arguments, in file order
        std::vector<std::string> materialLibraries;
    };

    // OBJ indices are 1-based; negative ones count back from the most recent element.
    bool ResolveIndex(int raw, std::size_t count, int& out)
    {
        if (raw > 0 && static_cast<std::size_t>(raw) <= count)
        {
            out = raw - 1;
            return true;
        }

        if (raw < 0 && static_cast<std::size_t>(-static_cast<long long>(raw)) <= count)
        {
            out = static_cast<int>(count) + raw;
            return true;
        }

        return false; // 0 or out of range
    }

    // ------------------------------------------------------------------
    // Pass 1: parse text into raw arrays and triangles
    // ------------------------------------------------------------------

    class Parser
    {
    public:
        Parser(const std::string& name, std::string& error)
            : m_Name(name), m_Error(error)
        {
        }

        bool Run(std::string_view text)
        {
            std::string joined; // used only for '\' line continuations
            int lineNumber = 0;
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
                ++lineNumber;

                if (!line.empty() && line.back() == '\\')
                {
                    if (joined.empty())
                    {
                        m_LineNumber = lineNumber; // report the first line of the statement
                    }

                    line.remove_suffix(1);
                    joined.append(line);
                    joined.push_back(' ');
                    continue;
                }

                if (!joined.empty())
                {
                    joined.append(line);
                    const bool ok = ParseLine(joined);
                    joined.clear();

                    if (!ok)
                        return false;

                    continue;
                }

                m_LineNumber = lineNumber;

                if (!ParseLine(line))
                    return false;
            }

            if (!joined.empty() && !ParseLine(joined))
                return false;

            if (m_SkippedFaces > 0)
            {
                Warn(std::to_string(m_SkippedFaces) + " face(s) with fewer than 3 distinct corners skipped");
            }

            return true;
        }

        ObjData& GetData() { return m_Data; }

    private:
        bool ParseLine(std::string_view line)
        {
            // strip comments
            if (const std::size_t hash = line.find('#'); hash != std::string_view::npos)
            {
                line = line.substr(0, hash);
            }

            std::string_view rest = line;
            const std::string_view keyword = NextToken(rest);

            if (keyword.empty())
                return true; // blank line

            if (keyword == "v")  return ParsePosition(rest);
            if (keyword == "vt") return ParseTexcoord(rest);
            if (keyword == "vn") return ParseNormal(rest);
            if (keyword == "f")  return ParseFace(rest);

            if (keyword == "usemtl")
            {
                SkipSpace(rest);
                m_CurrentMaterial = FindOrAddMaterial(std::string(TrimRight(rest)));
                return true;
            }

            if (keyword == "s")
            {
                const std::string_view value = NextToken(rest);
                int group = 0;

                if (value == "off" || value.empty())
                {
                    m_SmoothingGroup = 0;
                }
                else if (ParseInt(value, group) && group >= 0)
                {
                    m_SmoothingGroup = static_cast<std::uint32_t>(group);
                }
                else
                {
                    WarnOnce("s", "unrecognized smoothing group '" + std::string(value) + "', using smooth");
                    m_SmoothingGroup = 1;
                }

                return true;
            }

            // object/group names don't affect rendering (submeshes are split by material)
            if (keyword == "o" || keyword == "g")
                return true;

            if (keyword == "mtllib")
            {
                SkipSpace(rest);

                if (!rest.empty())
                    m_Data.materialLibraries.emplace_back(TrimRight(rest));

                return true;
            }

            WarnOnce(std::string(keyword), "unsupported statement '" + std::string(keyword) + "' ignored");
            return true;
        }

        bool ParsePosition(std::string_view rest)
        {
            float values[6] {};
            const int count = ParseFloats(rest, values, 6);

            if (count < 3)
                return Fail("vertex position needs 3 numbers");

            m_Data.positions.push_back({ values[0], values[1], values[2] });

            // "v x y z r g b" is a common extension; "v x y z w" (4 values) is a rational weight we ignore
            if (count == 6)
            {
                m_Data.colors.push_back(SrgbToLinear({ values[3], values[4], values[5] }));
                m_Data.hasColors = true;
            }
            else
            {
                m_Data.colors.push_back(glm::vec3(1.0f));
            }

            return true;
        }

        bool ParseTexcoord(std::string_view rest)
        {
            float values[3] {};

            if (ParseFloats(rest, values, 3) < 1)
                return Fail("texture coordinate needs at least 1 number");

            m_Data.texcoords.push_back({ values[0], values[1] });
            return true;
        }

        bool ParseNormal(std::string_view rest)
        {
            float values[3] {};

            if (ParseFloats(rest, values, 3) != 3)
                return Fail("normal needs 3 numbers");

            m_Data.normals.push_back({ values[0], values[1], values[2] });
            return true;
        }

        // "v", "v/vt", "v//vn" or "v/vt/vn"
        bool ParseCorner(std::string_view token, Corner& corner)
        {
            std::string_view parts[3];
            int partCount = 0;

            while (partCount < 3)
            {
                const std::size_t slash = token.find('/');
                parts[partCount++] = token.substr(0, slash);

                if (slash == std::string_view::npos)
                    break;

                token.remove_prefix(slash + 1);
            }

            int raw = 0;

            if (!ParseInt(parts[0], raw) || !ResolveIndex(raw, m_Data.positions.size(), corner.position))
                return Fail("invalid or out-of-range position index '" + std::string(parts[0]) + "'");

            if (partCount > 1 && !parts[1].empty())
            {
                if (!ParseInt(parts[1], raw) || !ResolveIndex(raw, m_Data.texcoords.size(), corner.texcoord))
                    return Fail("invalid or out-of-range texcoord index '" + std::string(parts[1]) + "'");
            }

            if (partCount > 2 && !parts[2].empty())
            {
                if (!ParseInt(parts[2], raw) || !ResolveIndex(raw, m_Data.normals.size(), corner.normal))
                    return Fail("invalid or out-of-range normal index '" + std::string(parts[2]) + "'");
            }

            return true;
        }

        bool ParseFace(std::string_view rest)
        {
            m_Corners.clear();

            for (std::string_view token = NextToken(rest); !token.empty(); token = NextToken(rest))
            {
                Corner corner;

                if (!ParseCorner(token, corner))
                    return false;

                // drop repeated consecutive corners (they only produce zero-area triangles)
                if (!m_Corners.empty() && m_Corners.back().position == corner.position)
                    continue;

                m_Corners.push_back(corner);
            }

            if (m_Corners.size() >= 2 && m_Corners.front().position == m_Corners.back().position)
            {
                m_Corners.pop_back(); // closing corner repeats the first
            }

            if (m_Corners.size() < 3)
            {
                ++m_SkippedFaces;
                return true;
            }

            if (m_CurrentMaterial == kNoMaterial)
            {
                m_CurrentMaterial = FindOrAddMaterial("Default");
            }

            // Fan triangulation: (0, i, i+1). Exact for convex polygons, which is what
            // exporters almost always write; concave n-gons would need ear clipping.
            const std::uint32_t polygon = m_Data.polygonCount++;

            for (std::size_t i = 1; i + 1 < m_Corners.size(); ++i)
            {
                Triangle triangle;
                triangle.corners[0] = m_Corners[0];
                triangle.corners[1] = m_Corners[i];
                triangle.corners[2] = m_Corners[i + 1];
                triangle.material = m_CurrentMaterial;
                triangle.smoothingGroup = m_SmoothingGroup;
                triangle.polygon = polygon;
                m_Data.triangles.push_back(triangle);
            }

            return true;
        }

        std::uint32_t FindOrAddMaterial(const std::string& name)
        {
            for (std::size_t i = 0; i < m_Data.materials.size(); ++i)
            {
                if (m_Data.materials[i].name == name)
                    return static_cast<std::uint32_t>(i);
            }

            Material material;
            material.name = name.empty() ? "Default" : name;
            m_Data.materials.push_back(material);
            return static_cast<std::uint32_t>(m_Data.materials.size() - 1);
        }

        bool Fail(const std::string& message)
        {
            m_Error = m_Name + ":" + std::to_string(m_LineNumber) + ": " + message;
            return false;
        }

        void Warn(const std::string& message) const
        {
            std::cerr << "OBJ warning (" << m_Name << "): " << message << std::endl;
        }

        // one warning per kind of problem, not one per line
        void WarnOnce(const std::string& key, const std::string& message)
        {
            if (m_Warned.insert(key).second)
            {
                std::cerr << "OBJ warning (" << m_Name << ":" << m_LineNumber << "): " << message << std::endl;
            }
        }

    private:
        static constexpr std::uint32_t kNoMaterial = UINT32_MAX;

        const std::string& m_Name;
        std::string& m_Error;

        ObjData m_Data;

        int m_LineNumber = 0;
        std::uint32_t m_CurrentMaterial = kNoMaterial;
        std::uint32_t m_SmoothingGroup = 1; // no "s" statement: smooth
        std::size_t m_SkippedFaces = 0;

        std::vector<Corner> m_Corners; // reused per face
        std::set<std::string> m_Warned;
    };

    // ------------------------------------------------------------------
    // Pass 2: generate missing normals and build indexed submeshes
    // ------------------------------------------------------------------

    // Identifies a unique output vertex. OBJ indexes position, texcoord and normal
    // separately; the GPU has one index per vertex, so every distinct combination
    // becomes its own vertex.
    struct VertexKey
    {
        int position;
        int texcoord;
        int normal;

        // For generated normals, which normal this corner gets:
        //   > 0 : the smooth normal of this smoothing group
        //   < 0 : -(polygon + 1), the flat normal of one face
        //     0 : normal comes from the file
        std::int64_t normalSource;

        bool operator==(const VertexKey&) const = default;
    };

    struct VertexKeyHash
    {
        std::size_t operator()(const VertexKey& key) const
        {
            std::uint64_t h = 1469598103934665603ull; // FNV-1a over the fields

            auto mix = [&h](std::uint64_t value)
            {
                h ^= value;
                h *= 1099511628211ull;
            };

            mix(static_cast<std::uint32_t>(key.position));
            mix(static_cast<std::uint32_t>(key.texcoord));
            mix(static_cast<std::uint32_t>(key.normal));
            mix(static_cast<std::uint64_t>(key.normalSource));
            return static_cast<std::size_t>(h);
        }
    };

    std::uint64_t SmoothKey(int position, std::uint32_t group)
    {
        return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(position)) << 32) | group;
    }

    ModelData BuildModel(const ObjData& data, const std::string& name)
    {
        // --- generated normals ---
        // Unnormalized cross products are proportional to triangle area, so summing them
        // weights big faces more than slivers.
        std::vector<glm::vec3> polygonNormals(data.polygonCount, glm::vec3(0.0f));
        std::unordered_map<std::uint64_t, glm::vec3> smoothNormals;

        for (const Triangle& triangle : data.triangles)
        {
            const Corner* c = triangle.corners;

            if (c[0].normal >= 0 && c[1].normal >= 0 && c[2].normal >= 0)
                continue; // fully specified by the file

            const glm::vec3& p0 = data.positions[c[0].position];
            const glm::vec3& p1 = data.positions[c[1].position];
            const glm::vec3& p2 = data.positions[c[2].position];
            const glm::vec3 faceNormal = glm::cross(p1 - p0, p2 - p0);

            polygonNormals[triangle.polygon] += faceNormal;

            if (triangle.smoothingGroup != 0)
            {
                // keyed by position, not by output vertex: corners that split only
                // because of a UV seam still share one smooth normal (no visible seam)
                for (const Corner& corner : triangle.corners)
                {
                    if (corner.normal < 0)
                        smoothNormals[SmoothKey(corner.position, triangle.smoothingGroup)] += faceNormal;
                }
            }
        }

        // --- deduplicate corners into indexed vertices, one submesh per material ---
        ModelData model;
        model.name = name;
        model.materials = data.materials;

        std::vector<MeshData> meshes(data.materials.size());
        std::vector<std::unordered_map<VertexKey, std::uint32_t, VertexKeyHash>> lookups(data.materials.size());

        for (const Triangle& triangle : data.triangles)
        {
            MeshData& mesh = meshes[triangle.material];
            auto& lookup = lookups[triangle.material];

            for (const Corner& corner : triangle.corners)
            {
                VertexKey key { corner.position, corner.texcoord, corner.normal, 0 };

                if (corner.normal < 0)
                {
                    key.normalSource = triangle.smoothingGroup != 0
                        ? static_cast<std::int64_t>(triangle.smoothingGroup)
                        : -static_cast<std::int64_t>(triangle.polygon) - 1;
                }

                auto [it, inserted] = lookup.try_emplace(key, static_cast<std::uint32_t>(mesh.vertices.size()));

                if (inserted)
                {
                    Vertex vertex;
                    vertex.position = data.positions[corner.position];
                    vertex.color = data.colors[corner.position];
                    vertex.uv = corner.texcoord >= 0 ? data.texcoords[corner.texcoord] : glm::vec2(0.0f);

                    if (corner.normal >= 0)
                        vertex.normal = SafeNormalize(data.normals[corner.normal]);
                    else if (triangle.smoothingGroup != 0)
                        vertex.normal = SafeNormalize(smoothNormals[SmoothKey(corner.position, triangle.smoothingGroup)]);
                    else
                        vertex.normal = SafeNormalize(polygonNormals[triangle.polygon]);

                    mesh.vertices.push_back(vertex);
                }

                mesh.indices.push_back(it->second);
            }
        }

        for (std::size_t i = 0; i < meshes.size(); ++i)
        {
            if (!meshes[i].vertices.empty())
            {
                model.submeshes.push_back({ std::move(meshes[i]), static_cast<std::uint32_t>(i) });
            }
        }

        return model;
    }

    // ------------------------------------------------------------------
    // Materials: .mtl libraries and their textures
    // ------------------------------------------------------------------

    std::filesystem::path PathFromUtf8(std::string_view text)
    {
        return std::filesystem::path(std::u8string(text.begin(), text.end()));
    }

    // "mtllib a.mtl b.mtl" lists several files, but file names may also contain
    // spaces ("mtllib my model.mtl"). Try the whole argument first, then split it.
    std::vector<std::filesystem::path> ResolveLibraries(const std::string& argument,
        const std::filesystem::path& baseDirectory)
    {
        std::error_code error;
        const std::filesystem::path whole = baseDirectory / PathFromUtf8(argument);

        if (std::filesystem::is_regular_file(whole, error))
            return { whole };

        std::vector<std::filesystem::path> files;
        std::string_view rest = argument;

        for (std::string_view token = NextToken(rest); !token.empty(); token = NextToken(rest))
        {
            files.push_back(baseDirectory / PathFromUtf8(token));
        }

        return files;
    }

    // Replaces the placeholder materials created by "usemtl" with their definitions
    // from the .mtl libraries, and decodes their textures. Missing libraries,
    // materials or images are reported but never fail the model: it still loads,
    // with plain colors where something could not be found.
    void ApplyMaterialLibraries(ModelData& model, const ObjData& data, const std::string& name,
        const std::filesystem::path& baseDirectory)
    {
        if (data.materialLibraries.empty())
            return;

        // the first definition of a name wins, as in most importers
        std::map<std::string, MtlLoader::MaterialDefinition> definitions;

        for (const std::string& argument : data.materialLibraries)
        {
            for (const std::filesystem::path& file : ResolveLibraries(argument, baseDirectory))
            {
                std::string error;
                auto library = MtlLoader::Load(file, error);

                if (!library)
                {
                    std::cerr << "OBJ warning (" << name << "): material library " << error
                              << "; using default materials" << std::endl;
                    continue;
                }

                for (MtlLoader::MaterialDefinition& definition : *library)
                {
                    definitions.try_emplace(definition.material.name, std::move(definition));
                }
            }
        }

        // each image is decoded once, however many materials use it
        std::map<std::filesystem::path, int> imageIndices;
        std::vector<std::string> undefined;

        for (Material& material : model.materials)
        {
            const auto found = definitions.find(material.name);

            if (found == definitions.end())
            {
                // faces before any "usemtl" use "Default", which no library has to define
                if (material.name != "Default")
                    undefined.push_back(material.name);

                continue;
            }

            const MtlLoader::MaterialDefinition& definition = found->second;
            material = definition.material;

            if (definition.diffuseMap.empty())
                continue;

            auto [cached, inserted] = imageIndices.try_emplace(definition.diffuseMap, -1);

            if (inserted)
            {
                std::string error;

                if (auto image = ImageLoader::Load(definition.diffuseMap, error))
                {
                    cached->second = static_cast<int>(model.images.size());
                    model.images.push_back(std::move(*image));
                }
                else
                {
                    std::cerr << "OBJ warning (" << name << "): texture for material '" << material.name
                              << "': " << error << "; using its color only" << std::endl;
                }
            }

            material.baseColorTexture = cached->second;
        }

        if (!undefined.empty())
        {
            std::cerr << "OBJ warning (" << name << "): " << undefined.size()
                      << " material(s) not found in the material libraries (first: '"
                      << undefined.front() << "'); using the default look" << std::endl;
        }
    }
}

namespace ObjLoader
{
    std::optional<ModelData> Parse(std::string_view text, const std::string& name, std::string& error,
        const std::optional<std::filesystem::path>& baseDirectory)
    {
        Parser parser(name, error);

        if (!parser.Run(text))
            return std::nullopt;

        const ObjData& data = parser.GetData();

        if (data.triangles.empty())
        {
            error = name + ": no faces found";
            return std::nullopt;
        }

        ModelData model = BuildModel(data, name);

        if (baseDirectory)
        {
            ApplyMaterialLibraries(model, data, name, *baseDirectory);
        }
        else if (!data.materialLibraries.empty())
        {
            std::cerr << "OBJ warning (" << name << "): mtllib ignored (parsed from memory, "
                         "no folder to look in)" << std::endl;
        }

        return model;
    }

    std::optional<ModelData> Load(const std::filesystem::path& path, std::string& error)
    {
        std::string text;

        if (!ReadFile(path, text))
        {
            error = "could not open '" + path.string() + "'";
            return std::nullopt;
        }

        // material libraries and textures are looked up next to the .obj file
        return Parse(text, path.filename().string(), error, path.parent_path());
    }
}
