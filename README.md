# Scene-OpenGL-1.1

Actually, I created this project for myself, but oh well.

A 3D forest scene in **OpenGL 1.1** that runs on **Windows XP**!
Created in Visual Studio 2019 and tested on Windows XP (VMware) and Windows 11.

Windows XP VM with 4 GB of RAM and a 4-core processor = **50–100 FPS**.

![Windows 11 screenshot](https://github.com/alextusky2-engine/Scene-OpenGL-1.1/blob/main/2.png)
![Windows XP screenshot](https://github.com/alextusky2-engine/Scene-OpenGL-1.1/blob/main/1.png)

## Features

- Hilly terrain generated from a noise heightmap, with a flat clearing at the start
- Hundreds of pine trees in three sizes, swaying slightly in the wind
- Thousands of grass tufts, drawn as crossed alpha-tested quads
- A winding stream with a carved bed, wet banks and semi-transparent animated water
- Fog and a sky gradient
- First-person camera with simple collision against tree trunks
- **No shaders and no external files**: every texture is generated in code, so the whole game is a single `.exe`
- Pure WinAPI + fixed-function OpenGL 1.1, no extra libraries

## Controls

| Key | Action |
| --- | --- |
| `W` `A` `S` `D` | Move |
| Mouse | Look around |
| `Shift` | Run |
| `Esc` | Exit |

The FPS counter is shown in the window title.

## Download

A ready-to-run build is in the [Releases](https://github.com/alextusky2-engine/Scene-OpenGL-1.1/releases) section.
It is built statically (`/MT`), so nothing else needs to be installed on Windows XP.

## Building

1. Open `3D_Forest_OpenGL 1.1.sln` in **Visual Studio 2019** (Community is enough).
2. In the Visual Studio Installer, make sure these components are installed:
   - *Desktop development with C++*
   - *C++ Windows XP Support for VS 2017 (v141) tools*
3. Set the configuration to **Release** and the platform to **x86**.
4. In the project properties, check:
   - **General → Platform Toolset:** `Visual Studio 2017 - Windows XP (v141_xp)`
   - **C/C++ → Code Generation → Runtime Library:** `Multi-threaded (/MT)`
   - **Linker → System → SubSystem:** `Windows (/SUBSYSTEM:WINDOWS)`
5. Build the solution. The `.exe` appears in the `Release` folder.

If you only want to run it on a modern Windows, the default toolset also works; the `v141_xp` toolset is needed only for Windows XP.

## Running on Windows XP in a virtual machine

- Install **VMware Tools** in the guest system.
- Enable **Accelerate 3D graphics** in the VM settings and give the VM at least 128 MB of video memory.
- Click inside the VM window and press `Ctrl+G` so the mouse is captured in relative mode.

## Settings

The block at the top of `main.cpp` lets you change the scene:

| Setting | Meaning |
| --- | --- |
| `WIN_W`, `WIN_H` | Window size |
| `TREE_COUNT` | Number of trees |
| `GRASS_COUNT` | Number of grass tufts |
| `VIEW_DIST` | Draw distance (fog end) |
| `GRASS_DIST` | Distance up to which grass is drawn |
| `WATER_BLEND` | `true` = transparent water, `false` = opaque water (faster on weak GPUs) |

If it runs slowly, try a 640x480 window, fewer trees and grass, and a shorter draw distance.

## License

This project is released under the [MIT License](LICENSE).
