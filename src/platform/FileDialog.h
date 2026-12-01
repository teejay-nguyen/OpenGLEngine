#pragma once

#include <filesystem>
#include <vector>

// Native "Open file" dialog for 3D model files.
namespace FileDialog
{
    // Shows a modal dialog (multi-select) owned by `nativeWindow` (an HWND on Windows,
    // may be null). Blocks until it closes. Returns the chosen files, or an empty list
    // if the user cancelled. Only implemented on Windows; elsewhere it returns an
    // empty list (drag-and-drop and the command line still work).
    std::vector<std::filesystem::path> OpenModelFiles(void* nativeWindow);
}
