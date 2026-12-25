#pragma once

#include <filesystem>
#include <functional>
#include <vector>

// Native "Open file" dialog for 3D model files.
namespace FileDialog
{
    // Shows a modal dialog (multi-select) owned by `nativeWindow` (an HWND on Windows,
    // may be null). Blocks until it closes. Returns the chosen files, or an empty list
    // if the user cancelled.
    //
    // Windows uses the system dialog. Elsewhere the dialog is a separate program
    // (zenity), so nothing answers the desktop for our window while it is open;
    // `whileOpen` is called regularly to do that. Windows does not need or call it.
    std::vector<std::filesystem::path> OpenModelFiles(void* nativeWindow,
        const std::function<void()>& whileOpen);
}
