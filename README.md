# GameEngineDevelopingCourse

## Requirements
1. Visual studio 2022
2. MSVC toolset v134 (or you can just import the default.vsconfig that lies at the root of the project)
3. Windows 10 SDK (10.0.19041.0)

## Installation steps (for Windows)
1. .\get_submodules.bat
2. Got to the Samples folder and choose any available sample
3. .\generate_vs2022.bat
4. .\cmake_output\build_win64\SampleName.sln

## How to launch the project
1. Install the Smart Command Line Arguments extension for visual studio. It will help you, believe me
2. Use the command line arguments in order to properly launch the project

### List of useful command line Arguments
1. `-project_root=/path/to/sample/root` (mandatory) is used to set a project root
2. `-wfd` (optional) is to wait for the debugger to attach to the process before continue processing

### List of useful buttons in Debug build
1. `F2` to reload game scripts

## Camera manager and minimap

Build `Game` and `Editor` using the installation steps above. Launch either executable with
`-project_root="<absolute path to Samples/SimpleScene>"`.
Game uses the existing mouse and WASD controls. In Editor, hold the right mouse button outside the UI to look around and move with WASD.

The **Cameras** window creates a third camera, assigns it to the main view, restores the original camera and deletes the third camera. Deleting the selected third camera leaves the main view empty; the minimap and UI remain available. The FOV slider allows comparing 45 and 60 degrees.

For a demonstration, rotate the main camera, edit a cube's `Position` in **Level Editor**, then use **Create third camera → Use third camera → Use original camera → Delete third camera**. The top-down minimap uses its own orthographic camera throughout. Camera creation is in `Game.cpp` and `GameEditor.cpp`; `RenderEngine::DrawView` binds the camera buffer once per view at `b2`, using elements 0 and 1.

To enable and run automated checks from `Samples/SimpleScene` after generating the solution:

```powershell
..\..\Tools\Build\CMake\bin\cmake.exe -S . -B cmake_output/build_win64 -DBUILD_CAMERA_TESTS=ON
..\..\Tools\Build\CMake\bin\cmake.exe --build cmake_output/build_win64 --config Debug --target Game Editor CameraManagerTests
..\..\Tools\Build\CMake\bin\ctest.exe --test-dir cmake_output/build_win64 -C Debug --output-on-failure
```

Repeat with `Release` in place of `Debug`. The tests cover camera lifecycle, invalid IDs, view assignments, snapshot independence, projection depth/aspect/FOV and camera switching in both ECS controllers. Both control tests exercise movement; the editor test also checks mouse rotation and briefly opens a native window without initializing the GPU. Each ECS suite runs in its own process because the bundled Flecs build caches component IDs between worlds.
