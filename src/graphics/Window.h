#pragma once

#include <glm/vec2.hpp>

#include <array>
#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

struct GLFWwindow;

// Engine-side input names, so code outside Window never needs GLFW headers.
enum class MouseButton
{
    Left,
    Right,
    Middle
};

enum class Key
{
    R, // reset view (default angle, framed)
    F, // frame the scene from the current angle
    B, // toggle bounds overlay
    U, // flip the up axis of the last added object
    O, // open file dialog (O or Ctrl+O)
    Delete, // clear the scene (Delete or Backspace)

    Count // number of keys (not a key)
};

class Window
{
public:
    Window();
    ~Window();

    // A Window owns the GLFW window and context, so it is non-copyable.
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool Create(int width = 1280, int height = 720, const char* title = "Graphics Engine");

    // Presents the frame, then polls events (which fills in next frame's input).
    void Update();

    // Keeps the desktop from marking the window "not responding" while something else
    // (a file dialog) has the user's attention. Input is dropped, so keys pressed
    // meanwhile do nothing; dropped files are kept.
    void PollEventsIgnoringInput();

    bool ShouldClose() const;

    // Framebuffer size in pixels (can differ from window size on high-DPI displays)
    int GetWidth() const { return m_Width; }
    int GetHeight() const { return m_Height; }
    float GetAspectRatio() const;

    // seconds since the window system was initialized
    double GetTime() const;

    // --- Input (state gathered during the most recent event poll) ---

    bool IsMouseButtonDown(MouseButton button) const;

    // true only on the frame the key went down
    bool WasKeyPressed(Key key) const;

    // cursor movement in screen coordinates since the last frame (+y = down)
    glm::vec2 GetMouseDelta() const { return m_MouseDelta; }

    // scroll wheel movement since the last frame (+y = scroll up / away from user)
    float GetScrollDelta() const { return m_ScrollDelta; }

    // Files dropped onto the window since the last call (empties the list).
    std::vector<std::filesystem::path> TakeDroppedPaths();

    // --- Platform ---

    // title is UTF-8
    void SetTitle(const std::string& title);

    // OS window handle (HWND on Windows) for native dialogs; null elsewhere
    void* GetNativeHandle() const;

private:
    void ProcessInput();
    void ClearInput();

    static void FramebufferSizeCallback(GLFWwindow* window, int width, int height);
    static void CursorPosCallback(GLFWwindow* window, double x, double y);
    static void ScrollCallback(GLFWwindow* window, double xOffset, double yOffset);
    static void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
    static void DropCallback(GLFWwindow* window, int count, const char** paths);

private:
    GLFWwindow* m_Window = nullptr;

    int m_Width = 0;
    int m_Height = 0;

    // Per-frame input. Callbacks accumulate into these during glfwPollEvents();
    // they are reset right before the next poll.
    glm::dvec2 m_LastCursorPos { 0.0 };
    glm::vec2 m_MouseDelta { 0.0f };
    float m_ScrollDelta = 0.0f;
    std::array<bool, static_cast<std::size_t>(Key::Count)> m_KeysPressed {};

    // kept until taken (not cleared per frame), so no drop is ever missed
    std::vector<std::filesystem::path> m_DroppedPaths;
};
