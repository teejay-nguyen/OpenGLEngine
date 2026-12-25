# Graphics Engine

A modern OpenGL graphics engine built from scratch in C++20 as a personal learning project.

The goal of this project is not only to learn modern OpenGL, but also to design a clean, maintainable rendering architecture similar to what would be found in a small game engine.

---

## Tech Stack

- **Language:** C++20
- **Graphics API:** OpenGL 4.6 Core
- **Windowing:** GLFW
- **OpenGL Loader:** GLAD
- **Math Library:** GLM
- **Image Decoding:** stb_image
- **Build System:** CMake + Ninja
- **Package Manager:** vcpkg (manifest mode, see `vcpkg.json`)

---

## Project Structure

```text
assets/
├── models/
├── shaders/

external/
└── glad/

src/
├── core/
├── graphics/
├── io/
├── math/
├── scene/
└── utils/
```

---

## Current Architecture

```text
Application
│
├── Window
│
└── Renderer
    │
    ├── Shader
    └── Mesh
```

---

## Screenshots

### First Triangle (v0.1.0)

<details>
  <summary></summary>
  
  <img src="docs/images/First%20Triangle.png" width="400" alt="First Triangle">
  
</details>

### Transforms

<details>
  <summary></summary>
  
  One indexed cube mesh drawn twice with different model matrices, under a perspective projection.

  <img src="docs/images/m2.png" width="400" alt="Two rotating cubes rendered with model/view/projection transforms">
  
</details>

### Orbit Camera

<details>
  <summary></summary>
  
  Default view of the ground grid (red X axis, blue Z axis), then after a left-drag orbit and scroll zoom.

  <img src="docs/images/m3_before.png" width="400" alt="Orbit camera default view of two cubes on a ground grid">
  <img src="docs/images/m3_after.png" width="400" alt="Orbit camera after orbiting and zooming in">
  
</details>

### Lighting

<details>
  <summary></summary>
  
  Blinn-Phong with a directional light and hemisphere ambient: flat-shaded cubes, a smooth-shaded sphere, and a non-uniformly scaled box lit correctly via the normal matrix.

  <img src="docs/images/m4.png" width="400" alt="Lit cubes, sphere and box on a ground grid">
  
</details>

### Models, Scene & Bounds

<details>
  <summary></summary>
  
  Scene built from Models (shared GPU data, multi-material submeshes), then with the bounds overlay (B): per-object world AABBs in yellow, whole-scene AABB in white.

  <img src="docs/images/m5.png" width="400" alt="Scene of models: cubes, sphere, slab and a two-material totem">
  <img src="docs/images/m5_bounds.png" width="400" alt="Same scene with per-object and scene bounding boxes drawn">
  
</details>

### OBJ Loading

<details>
  <summary></summary>
  
  Models loaded from hand-written OBJ parsing: a torus with generated smooth normals (no seam across its UV wrap), a hexagonal prism with n-gon caps and two materials, and a pyramid with explicit normals and vertex colors. Second image shows the bounds overlay.

  <img src="docs/images/m6.png" width="400" alt="Torus, hexagonal prism and vertex-colored pyramid loaded from OBJ files">
  <img src="docs/images/m6_bounds.png" width="400" alt="Same OBJ models with bounding boxes drawn">
  
</details>

### STL Loading

<details>
  <summary></summary>
  
  STL models alongside the OBJ ones: a binary pawn (header starting with "solid") whose welded vertices and 30° crease angle give a smooth body with sharp base and collar edges, and an ASCII gear with only hard edges. Second image shows the bounds overlay.

  <img src="docs/images/m7.png" width="400" alt="Pawn and gear loaded from STL files next to the OBJ models">
  <img src="docs/images/m7_bounds.png" width="400" alt="Same scene with bounding boxes drawn">
  
</details>

### Auto-Framing

<details>
  <summary></summary>
  
  The camera frames the scene on startup (R resets the angle and frames, F frames from the current angle), with near/far planes fitted each frame and the grid scaled in powers of 10. STL files are treated as Z-up, so the pawn stands upright without a manual rotation. Second image: U flips the gear's up axis and sets it back on the grid. Third: a 1.3 mm pawn, a 1.3 km pawn and one 5 km from the origin, each framed the same way.

  <img src="docs/images/m8.png" width="400" alt="Scene framed automatically with fitted clip planes">
  <img src="docs/images/m8_upaxis.png" width="400" alt="Gear flipped from Z-up to Y-up and placed on the grid">
  <img src="docs/images/m8_scale_tests.png" width="400" alt="Tiny, huge and far-away pawns framed identically">
  
</details>

### Opening Files

<details>
  <summary></summary>
  
  Models opened from the command line, the file dialog (O) or by dropping files or folders onto the window. Each file is set on the grid beside what is already open, and the camera re-frames everything. First image: two pawns and a gear passed on the command line (one pawn authored 5 km from the origin lands next to the other). Second: a pawn and a prism picked together in the file dialog, added beside a torus. Third: after clearing the scene (Delete), a folder and a file with non-ASCII names dropped onto the window.

  <img src="docs/images/m9_cli.png" width="400" alt="Pawns and gear opened from the command line">
  <img src="docs/images/m9_after_dialog.png" width="400" alt="Torus with a pawn and prism added from the file dialog">
  <img src="docs/images/m9_drop.png" width="400" alt="Pawn, pyramid and gear dropped onto the window">
  
</details>

### Textures and Materials

<details>
  <summary></summary>
  
  OBJ models read their .mtl material libraries: base colors, highlights and color textures (PNG/JPEG/TGA/BMP), stored as sRGB with mipmaps and anisotropic filtering. First image: a crate with a JPEG texture, a torus with a labeled UV test grid (A1 at the texture's bottom-left; readable letters mean the UVs are correct), and a prism whose two colors now come from prism.mtl. Second: an alpha cutout, where transparent texels are discarded to punch holes in a quad.

  <img src="docs/images/m10.png" width="400" alt="Textured crate, UV grid torus and prism with .mtl colors">
  <img src="docs/images/m10_cutout.png" width="400" alt="Quad with alpha cutout holes next to the UV grid torus">
  
</details>

---

## Planned Roadmap

**MVP goal:** load multiple 3D models (OBJ, STL) into a scene, with lighting and textures.

- [x] Window creation
- [x] OpenGL initialization
- [x] Shader abstraction
- [x] Mesh abstraction
- [x] Render first triangle
- [x] Vertex colors
- [x] Engineering cleanup (vcpkg manifest, move-only GPU resources, GL debug output)
- [x] Index buffers (EBOs)
- [x] Shader uniforms + transform system
- [x] Orbit camera (left drag: orbit, right/middle drag: pan, scroll: zoom, R: reset view)
- [x] Normals + basic lighting (Blinn-Phong, directional light, hemisphere ambient, sRGB output)
- [x] CPU mesh data / GPU mesh split, Model class (submeshes, materials, bounds; B: show bounds)
- [x] OBJ loader (hand-written: n-gons, negative indices, smoothing groups, generated normals, vertex colors)
- [x] STL loader (hand-written, ASCII + binary; vertex welding, crease-angle normals)
- [x] Auto-framing (camera fit to bounds, fitted near/far planes, scaled grid, Z-up/Y-up; F: frame, U: flip up axis)
- [x] Multiple models in a scene (models from any source laid out side by side on the grid)
- [x] Texture loading + OBJ materials (hand-written .mtl parser; PNG/JPEG/TGA/BMP via stb_image; sRGB textures, mipmaps, anisotropic filtering, alpha cutout)
- [x] File loading UX (command line / "Open with", drag-and-drop files or folders, native file dialog; O: open, Delete: clear)
- [ ] Engine MVP

### Post-MVP

- [ ] Dear ImGui editor UI (file browser, scene panel)
- [ ] Scene graph

---

## Building

### Requirements

- CMake 3.20+
- Ninja
- vcpkg (included as a submodule)
- Windows: MSYS2 MinGW
- Linux: GCC or Clang with C++20 support, the X11 development packages GLFW builds against, and `zenity` for the file dialog

On Fedora:

```bash
sudo dnf install libX11-devel libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel mesa-libGL-devel zenity
```

### Clone

```bash
git clone --recursive <repo-url>
cd OpenGLEngine
./vcpkg/bootstrap-vcpkg.bat   # Windows
./vcpkg/bootstrap-vcpkg.sh    # Linux
```

### Configure

Dependencies (GLFW, GLM, stb) are installed automatically from `vcpkg.json` on first configure.

```bash
cmake --preset default   # Windows
cmake --preset linux     # Linux
```

### Build

```bash
cmake --build --preset default   # Windows
cmake --build --preset linux     # Linux
```

### Run

Run from the repository root so `assets/` paths resolve:

```bash
./build/GraphicsEngine.exe   # Windows
./build/GraphicsEngine       # Linux
```

---

## Purpose

This repository serves as a long-term graphics programming journal. Rather than following a tutorial verbatim, each feature is implemented incrementally with an emphasis on understanding the underlying graphics pipeline, engine architecture, and modern C++ design.
