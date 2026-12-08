# Catmull–Rom Textured Ribbon

A compact C++17 and OpenGL graphics project that reads 2D control points, interpolates a smooth Catmull–Rom spline, and builds a textured ribbon along the curve.

The ribbon width is configurable, and the mesh can be displayed with its wireframe so its generated geometry is easy to inspect.

## Rendered output

![Rendered textured ribbon](output_screenshot.png)

## Features

- Reads control points from a text file.
- Interpolates the points with a Catmull–Rom spline.
- Generates a triangulated ribbon with adjustable width.
- Loads PNG or JPEG textures.
- Saves a screenshot as `output_screenshot.png` when the program starts.
- Lets you toggle the mesh wireframe while viewing the result.

## Requirements

- Windows
- MinGW-w64 with `g++`
- OpenGL and GDI+ system libraries

## Build

Open a terminal in the project folder and run:

```powershell
g++ -std=c++17 -O2 main.cpp -o catmull_rom.exe -lopengl32 -lgdi32 -luser32 -lgdiplus
```

## Run

```powershell
.\catmull_rom.exe points.txt sample_texture.png 0.35
```

The program accepts three inputs:

1. **Point list:** text file containing at least two `x,y` points. Rows may use commas or spaces.
2. **Texture:** PNG or JPEG image.
3. **Width:** positive number in the same coordinate units as the points.

Example:

```text
0,0
1,1
2,3
5,1
7,8
```

Press **W** to toggle the wireframe. Press **Esc** or **Q** to close the window.

## Project files

- `main.cpp` — OpenGL renderer, spline sampling, and ribbon mesh generation.
- `points.txt` — sample control points used for the included render.
- `sample_texture.png` — sample texture.
- `make_sample_texture.py` — script that recreates the sample texture.
- `output_screenshot.png` — rendered output image.
