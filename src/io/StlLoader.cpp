#include "StlLoader.h"

#include "ParseUtils.h"

#include <glm/trigonometric.hpp>

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <set>
#include <unordered_map>
#include <vector>

namespace
{
    using namespace ParseUtils;

    // Binary layout: 80-byte header, uint32 triangle count, then per triangle
    // 12 little-endian floats (normal, 3 corners) and a 2-byte "attribute" field.
    constexpr std::size_t kHeaderSize = 80;
    constexpr std::size_t kBinaryPrefixSize = kHeaderSize + 4;
    constexpr std::size_t kBinaryTriangleSize = 50;

    struct Facet
    {
        glm::vec3 normal; // as stored in the file (may be zero)
        glm::vec3 corners[3];
    };

    std::uint32_t ReadU32(const char* data)
    {
        std::uint32_t value;
        std::memcpy(&value, data, sizeof(value)); // memcpy: the data is not aligned
        return value;                             // (x86/ARM are little-endian, like STL)
    }

    glm::vec3 ReadVec3(const char* data)
    {
        float values[3];
        std::memcpy(values, data, sizeof(values));
        return { values[0], values[1], values[2] };
    }

    bool IsFinite(const glm::vec3& v)
    {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
    }

    std::optional<std::uint64_t> BinaryTriangleCount(std::string_view bytes)
    {
        if (bytes.size() < kBinaryPrefixSize)
            return std::nullopt;

        return ReadU32(bytes.data() + kHeaderSize);
    }

    bool StartsWithSolid(std::string_view bytes)
    {
        SkipSpace(bytes);

        while (!bytes.empty() && bytes.front() == '\n')
        {
            bytes.remove_prefix(1);
            SkipSpace(bytes);
        }

        return bytes.size() >= 5 && EqualsIgnoreCase(bytes.substr(0, 5), "solid");
    }

    void Warn(const std::string& name, const std::string& message)
    {
        std::cerr << "STL warning (" << name << "): " << message << std::endl;
    }

    // ------------------------------------------------------------------
    // Binary
    // ------------------------------------------------------------------

    bool ParseBinary(std::string_view bytes, const std::string& name, std::vector<Facet>& facets, std::string& error)
    {
        const std::uint64_t count = *BinaryTriangleCount(bytes);
        const std::uint64_t expectedSize = kBinaryPrefixSize + count * kBinaryTriangleSize;

        if (bytes.size() < expectedSize)
        {
            error = name + ": truncated binary STL (header says " + std::to_string(count)
                  + " triangles, file holds " + std::to_string((bytes.size() - kBinaryPrefixSize) / kBinaryTriangleSize) + ")";
            return false;
        }

        if (bytes.size() > expectedSize)
        {
            Warn(name, std::to_string(bytes.size() - expectedSize) + " trailing byte(s) ignored");
        }

        facets.reserve(static_cast<std::size_t>(count));

        for (std::uint64_t i = 0; i < count; ++i)
        {
            const char* record = bytes.data() + kBinaryPrefixSize + i * kBinaryTriangleSize;

            Facet facet;
            facet.normal = ReadVec3(record);
            facet.corners[0] = ReadVec3(record + 12);
            facet.corners[1] = ReadVec3(record + 24);
            facet.corners[2] = ReadVec3(record + 36);
            // record + 48: 2-byte attribute, unused by the standard (some tools store color)

            facets.push_back(facet);
        }

        return true;
    }

    // ------------------------------------------------------------------
    // ASCII
    // ------------------------------------------------------------------
    //   solid name
    //     facet normal nx ny nz
    //       outer loop
    //         vertex x y z   (x3)
    //       endloop
    //     endfacet
    //   endsolid name

    class AsciiParser
    {
    public:
        AsciiParser(const std::string& name, std::vector<Facet>& facets, std::string& error)
            : m_Name(name), m_Facets(facets), m_Error(error)
        {
        }

        bool Run(std::string_view text)
        {
            std::size_t start = 0;

            while (start < text.size())
            {
                std::size_t end = text.find('\n', start);

                if (end == std::string_view::npos)
                    end = text.size();

                std::string_view line = text.substr(start, end - start);
                start = end + 1;
                ++m_LineNumber;

                if (!ParseLine(line))
                    return false;
            }

            if (m_InFacet)
                return Fail("unexpected end of file inside a facet");

            return true;
        }

    private:
        bool ParseLine(std::string_view rest)
        {
            const std::string_view keyword = NextToken(rest);

            if (keyword.empty())
                return true;

            // the rest of these lines is a free-form name
            if (Is(keyword, "solid") || Is(keyword, "endsolid"))
                return true;

            if (Is(keyword, "facet"))
            {
                if (m_InFacet)
                    return Fail("'facet' inside another facet");

                m_InFacet = true;
                m_Polygon.clear();
                m_Normal = glm::vec3(0.0f);

                if (Is(NextToken(rest), "normal"))
                {
                    float values[3] {};

                    if (ParseFloats(rest, values, 3) != 3)
                        return Fail("facet normal needs 3 numbers");

                    m_Normal = { values[0], values[1], values[2] };
                }

                return true;
            }

            if (Is(keyword, "outer") || Is(keyword, "endloop"))
                return RequireFacet(keyword);

            if (Is(keyword, "vertex"))
            {
                if (!RequireFacet(keyword))
                    return false;

                float values[3] {};

                if (ParseFloats(rest, values, 3) != 3)
                    return Fail("vertex needs 3 numbers");

                m_Polygon.push_back({ values[0], values[1], values[2] });
                return true;
            }

            if (Is(keyword, "endfacet"))
            {
                if (!RequireFacet(keyword))
                    return false;

                if (m_Polygon.size() < 3)
                    return Fail("facet has fewer than 3 vertices");

                // the format means triangles, but fan-triangulate anything larger
                for (std::size_t i = 1; i + 1 < m_Polygon.size(); ++i)
                {
                    m_Facets.push_back({ m_Normal, { m_Polygon[0], m_Polygon[i], m_Polygon[i + 1] } });
                }

                m_InFacet = false;
                return true;
            }

            if (m_Warned.insert(std::string(keyword)).second)
            {
                Warn(m_Name, "line " + std::to_string(m_LineNumber) + ": unknown keyword '"
                    + std::string(keyword) + "' ignored");
            }

            return true;
        }

        static bool Is(std::string_view token, std::string_view keyword)
        {
            return EqualsIgnoreCase(token, keyword);
        }

        bool RequireFacet(std::string_view keyword)
        {
            if (!m_InFacet)
                return Fail("'" + std::string(keyword) + "' outside a facet");

            return true;
        }

        bool Fail(const std::string& message)
        {
            m_Error = m_Name + ":" + std::to_string(m_LineNumber) + ": " + message;
            return false;
        }

    private:
        const std::string& m_Name;
        std::vector<Facet>& m_Facets;
        std::string& m_Error;

        int m_LineNumber = 0;
        bool m_InFacet = false;
        glm::vec3 m_Normal { 0.0f };
        std::vector<glm::vec3> m_Polygon;
        std::set<std::string> m_Warned;
    };

    // ------------------------------------------------------------------
    // Welding and normals
    // ------------------------------------------------------------------

    // Hashable bit pattern of a vec3. Welding uses exact equality: corners shared
    // by neighbouring facets are written from the same float, so they match bit-for-bit.
    struct Vec3Key
    {
        std::uint32_t x, y, z;

        explicit Vec3Key(const glm::vec3& v)
            // + 0.0f turns -0.0 into +0.0 so the two zeros weld together
            : x(std::bit_cast<std::uint32_t>(v.x + 0.0f))
            , y(std::bit_cast<std::uint32_t>(v.y + 0.0f))
            , z(std::bit_cast<std::uint32_t>(v.z + 0.0f))
        {
        }

        bool operator==(const Vec3Key&) const = default;
    };

    std::uint64_t HashMix(std::uint64_t h, std::uint64_t value)
    {
        h ^= value;
        return h * 1099511628211ull; // FNV-1a step
    }

    struct Vec3KeyHash
    {
        std::size_t operator()(const Vec3Key& key) const
        {
            std::uint64_t h = 1469598103934665603ull;
            h = HashMix(h, key.x);
            h = HashMix(h, key.y);
            h = HashMix(h, key.z);
            return static_cast<std::size_t>(h);
        }
    };

    // An output vertex: a welded position plus the normal it ends up with.
    struct VertexKey
    {
        std::uint32_t position;
        Vec3Key normal;

        bool operator==(const VertexKey&) const = default;
    };

    struct VertexKeyHash
    {
        std::size_t operator()(const VertexKey& key) const
        {
            return HashMix(Vec3KeyHash{}(key.normal), key.position);
        }
    };

    ModelData BuildModel(const std::vector<Facet>& facets, const std::string& name, const StlLoader::Options& options)
    {
        // --- weld positions, drop degenerate facets ---
        std::vector<glm::vec3> positions;
        std::unordered_map<Vec3Key, std::uint32_t, Vec3KeyHash> positionLookup;
        positionLookup.reserve(facets.size());

        struct Face
        {
            std::uint32_t corners[3];
            glm::vec3 areaNormal; // cross product: direction = normal, length = 2 * area
            glm::vec3 unitNormal;
        };

        std::vector<Face> faces;
        faces.reserve(facets.size());

        std::size_t skippedDegenerate = 0;
        std::size_t skippedInvalid = 0;
        std::size_t normalMismatches = 0;

        for (const Facet& facet : facets)
        {
            if (!IsFinite(facet.corners[0]) || !IsFinite(facet.corners[1]) || !IsFinite(facet.corners[2]))
            {
                ++skippedInvalid;
                continue;
            }

            const glm::vec3 areaNormal = glm::cross(facet.corners[1] - facet.corners[0],
                                                    facet.corners[2] - facet.corners[0]);

            if (glm::dot(areaNormal, areaNormal) < 1e-30f)
            {
                ++skippedDegenerate;
                continue;
            }

            Face face;

            for (int k = 0; k < 3; ++k)
            {
                auto [it, inserted] = positionLookup.try_emplace(
                    Vec3Key(facet.corners[k]), static_cast<std::uint32_t>(positions.size()));

                if (inserted)
                    positions.push_back(facet.corners[k]);

                face.corners[k] = it->second;
            }

            // welding can collapse a sliver facet onto an edge
            if (face.corners[0] == face.corners[1] || face.corners[1] == face.corners[2] ||
                face.corners[0] == face.corners[2])
            {
                ++skippedDegenerate;
                continue;
            }

            face.areaNormal = areaNormal;
            face.unitNormal = SafeNormalize(areaNormal);

            // The winding decides which side is the front (and what culling keeps),
            // so it wins; a stored normal pointing the other way is only reported.
            if (IsFinite(facet.normal) && glm::dot(facet.normal, face.unitNormal) < 0.0f)
                ++normalMismatches;

            faces.push_back(face);
        }

        if (skippedDegenerate > 0)
            Warn(name, std::to_string(skippedDegenerate) + " degenerate (zero-area) facet(s) skipped");

        if (skippedInvalid > 0)
            Warn(name, std::to_string(skippedInvalid) + " facet(s) with NaN/infinite coordinates skipped");

        if (normalMismatches > 0)
            Warn(name, std::to_string(normalMismatches)
                + " stored facet normal(s) disagree with the winding; using the winding");

        // --- faces around each position (compressed adjacency lists) ---
        std::vector<std::uint32_t> adjacencyStart(positions.size() + 1, 0);

        for (const Face& face : faces)
            for (std::uint32_t corner : face.corners)
                ++adjacencyStart[corner + 1];

        for (std::size_t i = 1; i < adjacencyStart.size(); ++i)
            adjacencyStart[i] += adjacencyStart[i - 1];

        std::vector<std::uint32_t> adjacency(adjacencyStart.back());
        std::vector<std::uint32_t> fill(adjacencyStart.begin(), adjacencyStart.end() - 1);

        for (std::uint32_t f = 0; f < faces.size(); ++f)
            for (std::uint32_t corner : faces[f].corners)
                adjacency[fill[corner]++] = f;

        // --- crease-angle normals, deduplicated into indexed vertices ---
        // A corner's normal averages (area-weighted) the faces around its position that
        // are within the crease angle of its own face. Corners on a smooth surface agree
        // and share one vertex; across a sharp edge they differ and the vertex splits.
        const float cosCrease = std::cos(glm::radians(glm::clamp(options.creaseAngleDegrees, 0.0f, 180.0f)));

        MeshData mesh;
        mesh.indices.reserve(faces.size() * 3);

        std::unordered_map<VertexKey, std::uint32_t, VertexKeyHash> vertexLookup;
        vertexLookup.reserve(positions.size() * 2);

        for (std::uint32_t f = 0; f < faces.size(); ++f)
        {
            const Face& face = faces[f];

            for (std::uint32_t corner : face.corners)
            {
                glm::vec3 sum(0.0f);

                for (std::uint32_t i = adjacencyStart[corner]; i < adjacencyStart[corner + 1]; ++i)
                {
                    const Face& neighbour = faces[adjacency[i]];

                    // a face always counts itself (its dot with itself can round below cos(0) = 1)
                    if (adjacency[i] == f || glm::dot(face.unitNormal, neighbour.unitNormal) >= cosCrease)
                        sum += neighbour.areaNormal;
                }

                const glm::vec3 normal = SafeNormalize(sum);

                auto [it, inserted] = vertexLookup.try_emplace(
                    VertexKey { corner, Vec3Key(normal) }, static_cast<std::uint32_t>(mesh.vertices.size()));

                if (inserted)
                {
                    Vertex vertex;
                    vertex.position = positions[corner];
                    vertex.normal = normal;
                    vertex.color = glm::vec3(1.0f);
                    mesh.vertices.push_back(vertex);
                }

                mesh.indices.push_back(it->second);
            }
        }

        ModelData model;
        model.name = name;
        model.materials.emplace_back();
        model.upAxis = UpAxis::Z; // STL comes from CAD / 3D printing, which is Z-up

        if (!mesh.indices.empty())
            model.submeshes.push_back({ std::move(mesh), 0 });

        return model;
    }
}

namespace StlLoader
{
    std::optional<ModelData> Parse(std::string_view bytes, const std::string& name, std::string& error,
        const Options& options)
    {
        std::vector<Facet> facets;

        const std::optional<std::uint64_t> binaryCount = BinaryTriangleCount(bytes);
        const bool sizeMatchesBinary = binaryCount &&
            bytes.size() == kBinaryPrefixSize + *binaryCount * kBinaryTriangleSize;

        if (sizeMatchesBinary || (binaryCount && !StartsWithSolid(bytes)))
        {
            if (!ParseBinary(bytes, name, facets, error))
                return std::nullopt;
        }
        else if (StartsWithSolid(bytes))
        {
            AsciiParser parser(name, facets, error);

            if (!parser.Run(bytes))
                return std::nullopt;
        }
        else
        {
            error = name + ": too small to be an STL file";
            return std::nullopt;
        }

        ModelData model = BuildModel(facets, name, options);

        if (model.submeshes.empty())
        {
            error = name + ": no valid triangles found";
            return std::nullopt;
        }

        return model;
    }

    std::optional<ModelData> Load(const std::filesystem::path& path, std::string& error, const Options& options)
    {
        std::string bytes;

        if (!ReadFile(path, bytes))
        {
            error = "could not open '" + path.string() + "'";
            return std::nullopt;
        }

        return Parse(bytes, path.filename().string(), error, options);
    }
}
