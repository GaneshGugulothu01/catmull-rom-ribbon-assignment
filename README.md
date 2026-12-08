# Catmull–Rom Textured Ribbon

This small C++/OpenGL project reads 2D control points, samples a Catmull–Rom spline, and builds a textured ribbon along it. The input points are the ones supplied with the assignment. The ribbon width is passed in the same coordinate units as the points.

## Build (Windows, MinGW-w64)

```powershell
g++ -std=c++17 -O2 main.cpp -o catmull_rom.exe -lopengl32 -lgdi32 -luser32 -lgdiplus
```

## Run

```powershell
.\catmull_rom.exe points.txt sample_texture.png 0.35
```

The three command-line inputs are a point-list text file, a PNG or JPEG texture, and a positive width. Point rows may use commas or spaces. The program writes `output_screenshot.png` in its current directory when it starts. Press **W** to toggle the mesh wireframe and **Esc** or **Q** to close the window.

The included screenshot was captured from the OpenGL output using the sample texture and width `0.35`.
