cmake_minimum_required(VERSION 3.20)

project(GraphicsEngine)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(glfw3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)

# stb is header-only; vcpkg's FindStb module sets Stb_INCLUDE_DIR
find_package(Stb REQUIRED)

add_executable(GraphicsEngine
    src/main.cpp

    src/core/Application.cpp

    src/graphics/Window.cpp
    src/graphics/Renderer.cpp
    src/graphics/Shader.cpp
    src/graphics/Mesh.cpp
    src/graphics/Primitives.cpp
    src/graphics/Model.cpp
    src/graphics/Texture.cpp

    src/scene/Transform.cpp
    src/scene/OrbitCamera.cpp
    src/scene/Scene.cpp

    src/io/ObjLoader.cpp
    src/io/StlLoader.cpp
    src/io/ModelLoader.cpp
    src/io/MtlLoader.cpp
    src/io/ImageLoader.cpp

    src/platform/FileDialog.cpp

    external/glad/src/glad.c
)

target_include_directories(GraphicsEngine PRIVATE
    external/glad/include
    src
)

# SYSTEM: third-party headers do not trigger our warnings
target_include_directories(GraphicsEngine SYSTEM PRIVATE ${Stb_INCLUDE_DIR})

target_link_libraries(GraphicsEngine PRIVATE
    glfw
    glm::glm
)

# Windows: comdlg32 for the Open dialog, shell32 for the UTF-16 command line
if(WIN32)
    target_link_libraries(GraphicsEngine PRIVATE comdlg32 shell32)
endif()
