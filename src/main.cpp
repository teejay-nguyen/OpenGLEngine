#include "core/Application.h"

#include <filesystem>
#include <iostream>
#include <system_error>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace
{
    namespace fs = std::filesystem;

    // Command-line arguments as paths. On Windows, argv is in the legacy "ANSI" code
    // page, so a file named e.g. "模型.stl" would arrive as "??.stl"; the wide
    // (UTF-16) command line keeps every character.
    std::vector<fs::path> GetArguments(int argc, char** argv)
    {
        std::vector<fs::path> arguments;

#ifdef _WIN32
        (void)argc;
        (void)argv;

        int count = 0;

        if (LPWSTR* wideArgv = CommandLineToArgvW(GetCommandLineW(), &count))
        {
            for (int i = 1; i < count; ++i)
            {
                arguments.emplace_back(wideArgv[i]);
            }

            LocalFree(wideArgv);
        }
#else
        for (int i = 1; i < argc; ++i)
        {
            arguments.emplace_back(argv[i]);
        }
#endif

        return arguments;
    }

    fs::path GetExecutablePath(char** argv)
    {
#ifdef _WIN32
        (void)argv;
        std::wstring buffer(MAX_PATH, L'\0');
        DWORD length = 0;

        // the path can be longer than MAX_PATH; grow until it fits
        while ((length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()))) == buffer.size())
        {
            buffer.resize(buffer.size() * 2);
        }

        buffer.resize(length);
        return buffer;
#else
        std::error_code error;
        const fs::path self = fs::read_symlink("/proc/self/exe", error);
        return error ? fs::absolute(argv[0]) : self;
#endif
    }

    // Shaders and demo models are loaded with paths relative to the project root.
    // Launching the exe from Explorer ("Open with", or dropping a file onto the exe)
    // starts it in some other folder, so find the root next to or above the exe.
    void ChangeToAssetRoot(char** argv)
    {
        const fs::path marker = fs::path("assets") / "shaders";
        std::error_code error;

        if (fs::is_directory(marker, error))
        {
            return; // already there (the usual case when run from the project)
        }

        for (fs::path folder = GetExecutablePath(argv).parent_path();
             !folder.empty(); folder = folder.parent_path())
        {
            if (fs::is_directory(folder / marker, error))
            {
                fs::current_path(folder, error);
                return;
            }

            if (folder == folder.parent_path())
            {
                break; // reached the drive root
            }
        }

        std::cerr << "Warning: could not find the assets folder" << std::endl;
    }
}

int main(int argc, char** argv)
{
    // resolve file arguments against the folder the user launched from,
    // before the working directory changes
    std::vector<fs::path> files;

    for (const fs::path& argument : GetArguments(argc, argv))
    {
        std::error_code error;
        const fs::path absolute = fs::absolute(argument, error);
        files.push_back(error ? argument : absolute);
    }

    ChangeToAssetRoot(argv);

    Application app;
    app.Run(files);

    return 0;
}
