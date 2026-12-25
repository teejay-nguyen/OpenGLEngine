#include "FileDialog.h"

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>

#include <iostream>
#include <string>

namespace FileDialog
{
    std::vector<std::filesystem::path> OpenModelFiles(void* nativeWindow,
        const std::function<void()>&)
    {
        // Receives the selection. Multi-select results are packed as
        // "folder\0name1\0name2\0\0" (or just "fullpath\0\0" for one file),
        // so the buffer must hold several names.
        std::wstring buffer(32 * 1024, L'\0');

        // Filters are pairs of "label\0pattern\0", ending with an extra \0.
        static constexpr wchar_t kFilter[] =
            L"3D models (*.obj, *.stl)\0*.obj;*.stl\0"
            L"Wavefront OBJ (*.obj)\0*.obj\0"
            L"STL (*.stl)\0*.stl\0"
            L"All files (*.*)\0*.*\0";

        OPENFILENAMEW dialog {};
        dialog.lStructSize = sizeof(dialog);
        dialog.hwndOwner = static_cast<HWND>(nativeWindow);
        dialog.lpstrFilter = kFilter;
        dialog.lpstrFile = buffer.data();
        dialog.nMaxFile = static_cast<DWORD>(buffer.size());
        dialog.lpstrTitle = L"Open model";

        // OFN_NOCHANGEDIR matters: without it, browsing changes the process's working
        // directory and every relative path (shaders, assets) stops resolving.
        dialog.Flags = OFN_EXPLORER | OFN_ALLOWMULTISELECT | OFN_FILEMUSTEXIST |
                       OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

        std::vector<std::filesystem::path> paths;

        if (!GetOpenFileNameW(&dialog))
        {
            // 0 = cancelled; anything else is a real error (e.g. buffer too small)
            if (const DWORD error = CommDlgExtendedError())
            {
                std::cerr << "File dialog failed (error " << error << ")" << std::endl;
            }

            return paths;
        }

        const wchar_t* cursor = buffer.c_str();
        const std::filesystem::path first = cursor;
        cursor += first.native().size() + 1;

        if (*cursor == L'\0')
        {
            paths.push_back(first); // a single, full path
            return paths;
        }

        // folder followed by names
        while (*cursor != L'\0')
        {
            const std::wstring name = cursor;
            paths.push_back(first / name);
            cursor += name.size() + 1;
        }

        return paths;
    }
}

#else

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <poll.h>
#include <spawn.h>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace
{
    // Reads everything the dialog prints, calling `whileOpen` between reads.
    std::string ReadUntilClosed(int fd, const std::function<void()>& whileOpen)
    {
        std::string output;
        char chunk[4096];

        while (true)
        {
            pollfd request { fd, POLLIN, 0 };
            const int ready = poll(&request, 1, 16); // ms

            if (ready > 0)
            {
                const ssize_t count = read(fd, chunk, sizeof(chunk));

                if (count > 0)
                {
                    output.append(chunk, static_cast<std::size_t>(count));
                }
                else if (count == 0 || errno != EINTR)
                {
                    return output; // the dialog closed its end
                }
            }
            else if (ready < 0 && errno != EINTR)
            {
                return output;
            }

            if (whileOpen)
            {
                whileOpen();
            }
        }
    }
}

namespace FileDialog
{
    std::vector<std::filesystem::path> OpenModelFiles(void*,
        const std::function<void()>& whileOpen)
    {
        // Started directly rather than through a shell, so nothing needs quoting.
        // Patterns are case-sensitive here, unlike on Windows.
        const char* arguments[] = {
            "zenity", "--file-selection", "--multiple", "--separator=\n",
            "--title=Open model",
            "--file-filter=3D models (*.obj, *.stl) | *.obj *.stl *.OBJ *.STL",
            "--file-filter=Wavefront OBJ (*.obj) | *.obj *.OBJ",
            "--file-filter=STL (*.stl) | *.stl *.STL",
            "--file-filter=All files | *",
            nullptr
        };

        int pipeEnds[2];

        if (pipe(pipeEnds) != 0)
        {
            std::cerr << "File dialog failed: " << std::strerror(errno) << std::endl;
            return {};
        }

        // the child only keeps the copy that becomes its stdout; a leftover write end
        // would keep the pipe open after the dialog closes
        fcntl(pipeEnds[0], F_SETFD, FD_CLOEXEC);
        fcntl(pipeEnds[1], F_SETFD, FD_CLOEXEC);

        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_adddup2(&actions, pipeEnds[1], STDOUT_FILENO);

        pid_t child = 0;
        const int error = posix_spawnp(&child, arguments[0], &actions, nullptr,
            const_cast<char**>(arguments), environ);

        posix_spawn_file_actions_destroy(&actions);
        close(pipeEnds[1]);

        if (error != 0)
        {
            close(pipeEnds[0]);
            std::cerr << "Could not open the file dialog (" << std::strerror(error)
                      << "). Install zenity, or drop files onto the window" << std::endl;
            return {};
        }

        const std::string output = ReadUntilClosed(pipeEnds[0], whileOpen);
        close(pipeEnds[0]);

        int status = 0;

        while (waitpid(child, &status, 0) < 0 && errno == EINTR)
        {
        }

        // 0 = files chosen, 1 = cancelled
        if (!WIFEXITED(status) || WEXITSTATUS(status) > 1)
        {
            std::cerr << "File dialog failed" << std::endl;
            return {};
        }

        std::vector<std::filesystem::path> paths;
        std::istringstream lines(output);

        for (std::string line; std::getline(lines, line);)
        {
            if (!line.empty())
            {
                paths.emplace_back(line);
            }
        }

        return paths;
    }
}

#endif
