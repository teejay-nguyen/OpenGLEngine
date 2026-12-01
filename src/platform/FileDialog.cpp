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
    std::vector<std::filesystem::path> OpenModelFiles(void* nativeWindow)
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

namespace FileDialog
{
    std::vector<std::filesystem::path> OpenModelFiles(void*)
    {
        return {};
    }
}

#endif
