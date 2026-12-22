# Slop Engine

On Metal the sandbox draws two gradient squares on a blue-gray background.
The larger square spins in place slightly left of center. The smaller one
orbits the center and turns with its orbit. One turn takes four seconds.
Watch the left side of the orbit. The second pass clears depth to 1.0,
so the farther square overwrites the nearer one where they overlap.
Change the second depth load operation to LOAD to keep the near square in front.
Resize the window to see both squares keep their proportions.

Use W/A/S/D to move the camera relative to the screen. Q turns the camera
counterclockwise and E turns it clockwise. The scene turns the opposite way.
Z moves forward and X moves backward. R resets position and rotation
while keeping the current projection and animation.

Press P to switch between perspective (default) and orthographic projection.
The orbiting square is closer to the camera. Try moving forward in each
mode. Perspective makes nearer objects appear larger. Orthographic projection
keeps their size constant until they cross a clipping plane.

Other backends still clear the window to blue-gray because the sample
ships only Metal Shading Language (MSL) shaders. Close the window to exit.

## Build and run

Use CMake 3.24 or newer and a C++23 compiler. FetchContent downloads SDL 3.2.30
and GLM 1.0.3 on the first configure. The camera and sandbox use GLM.
Run these commands from the project root.

```sh
cmake -S . -B build
cmake --build build
./build/sandbox/sandbox
```

With Visual Studio's default multi-configuration generator, run
`build\sandbox\Debug\sandbox.exe` after building.

## Device and resource ownership

The sandbox selects the GPU backend with `slop::create_device(slop::Backend::SDL)`.
The device creates resources and command buffers through the public RHI
interfaces. Each factory returns a `std::unique_ptr` owned by the caller.
Keep the device alive until its resources are destroyed and the window
alive until its swapchain is destroyed. Use resources from the same device
when uploading, binding or drawing.

## Upload once, draw every frame

1. At startup, `create_triangle_pipeline()` in `sandbox/main.cpp` loads
   `shaders/triangle.metal` beside the executable. CMake copies it there
   from `sandbox/shaders/`. The pipeline uses the swapchain color format
   and can outlive both shader objects.
2. Four vertices occupy 80 bytes. Six 16-bit indices occupy 12 bytes.
   The sandbox uploads both buffers once using two transfer buffers and
   a single command buffer submission. SDL defers freeing the transfer
   buffers until the copies finish.
3. Each frame, `CommandBuffer::acquire_swapchain_texture()` borrows
   the color texture and returns its pixel dimensions. The sandbox skips
   drawing if the window has no drawable surface. On Metal it creates
   its own depth texture on first use and whenever those dimensions change.
   `TextureDesc` pairs `TextureFormat::DEPTH16_UNORM` with
   `TextureUsage::DEPTH_STENCIL_TARGET`. The SDL backend translates both
   values. Without a compatible shader the sandbox runs one color-only
   clear pass. A color-only pipeline also omits the depth format.
4. The example uses two passes to demonstrate attachment lifetimes.
   The first clears both targets, draws the near square and stores both.
   The second loads color, clears depth, draws the far square and stores only the color.
   Depth can be discarded after the last draw. Both squares would normally
   fit in one pass. Each pass binds its own pipeline and buffers.
   Each call to `draw_square` pushes `projection * view * model`
   to vertex slot 0. Both squares share the same view matrix, the inverse
   of the camera's world transform.
   Read each product from right to left. With `T * R * S`, the translation
   places the center after rotation. With `R * T * S`, rotation also turns
   the offset around the origin. The camera uses the swapchain aspect ratio for both projections.
   `draw_indexed(6)` reads two triples of indices, `0, 1, 2` and `0, 2, 3`.
   Vertices 0 and 2 form the shared diagonal. Each vertex holds a position
   at byte 0 and RGB at byte 8, with a 20-byte stride.
5. Each scoped `RenderPass` ends at its closing brace. A single
   `submit()` queues the frame for presentation after both passes end.

The window, device, swapchain, pipeline and both buffers live outside the
loop. The render command buffer and its passes belong to one frame. If the
command buffer leaves scope early, it submits after acquiring a texture because SDL forbids
cancellation at that point. Otherwise it cancels unsubmitted work.
