#pragma once

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

#include <charconv>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>

// Small helpers shared by the hand-written model parsers.
namespace ParseUtils
{
    // Reads a whole file into memory (binary mode: bytes are untouched).
    inline bool ReadFile(const std::filesystem::path& path, std::string& out)
    {
        std::ifstream file(path, std::ios::binary | std::ios::ate);

        if (!file)
        {
            return false;
        }

        const std::streamsize size = file.tellg();

        if (size < 0)
        {
            return false;
        }

        out.resize(static_cast<std::size_t>(size));
        file.seekg(0);
        return static_cast<bool>(file.read(out.data(), size)) || size == 0;
    }

    inline bool IsSpace(char c)
    {
        return c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v';
    }

    inline void SkipSpace(std::string_view& text)
    {
        while (!text.empty() && IsSpace(text.front()))
        {
            text.remove_prefix(1);
        }
    }

    inline std::string_view TrimRight(std::string_view text)
    {
        while (!text.empty() && IsSpace(text.back()))
        {
            text.remove_suffix(1);
        }

        return text;
    }

    // Splits off the next whitespace-separated token (empty at end of line).
    inline std::string_view NextToken(std::string_view& text)
    {
        SkipSpace(text);

        std::size_t length = 0;

        while (length < text.size() && !IsSpace(text[length]))
        {
            ++length;
        }

        std::string_view token = text.substr(0, length);
        text.remove_prefix(length);
        return token;
    }

    // std::from_chars is locale-independent and much faster than streams,
    // which matters for files with millions of numbers.
    inline bool ParseFloat(std::string_view token, float& out)
    {
        if (!token.empty() && token.front() == '+')
        {
            token.remove_prefix(1); // from_chars rejects a leading '+'
        }

        const char* end = token.data() + token.size();
        auto [ptr, ec] = std::from_chars(token.data(), end, out);
        return ec == std::errc() && ptr == end && !token.empty();
    }

    inline bool ParseInt(std::string_view token, int& out)
    {
        if (!token.empty() && token.front() == '+')
        {
            token.remove_prefix(1);
        }

        const char* end = token.data() + token.size();
        auto [ptr, ec] = std::from_chars(token.data(), end, out);
        return ec == std::errc() && ptr == end && !token.empty();
    }

    // Reads up to `maxCount` floats from the rest of a line. Returns how many were read,
    // or -1 if a token is not a number.
    inline int ParseFloats(std::string_view rest, float* out, int maxCount)
    {
        int count = 0;

        for (std::string_view token = NextToken(rest); !token.empty(); token = NextToken(rest))
        {
            if (count == maxCount)
            {
                break; // extra components are ignored
            }

            if (!ParseFloat(token, out[count]))
            {
                return -1;
            }

            ++count;
        }

        return count;
    }

    // Case-insensitive ASCII comparison (STL keywords are sometimes upper case).
    inline bool EqualsIgnoreCase(std::string_view a, std::string_view b)
    {
        if (a.size() != b.size())
        {
            return false;
        }

        for (std::size_t i = 0; i < a.size(); ++i)
        {
            const auto lower = [](char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; };

            if (lower(a[i]) != lower(b[i]))
            {
                return false;
            }
        }

        return true;
    }

    inline glm::vec3 SafeNormalize(const glm::vec3& v)
    {
        const float lengthSquared = glm::dot(v, v);

        // degenerate (zero-area) faces have no direction; pick "up" rather than NaN
        if (lengthSquared < 1e-24f)
        {
            return { 0.0f, 1.0f, 0.0f };
        }

        return v / std::sqrt(lengthSquared);
    }
}
