# Vehicle weather 1.4.32 · 独立天气模块

## 从这里开始

[车辆雨水](rain/README.md)包含车身与玻璃碰撞、液滴汇流、雨刮推水、轮拱积水和体积雾。模拟用单独的三角面区分尾翼和下层车身。车辆进隧道时停止接收新雨，已有水膜会逐渐流走。多车可并行更新。体积云和[雨声](audio/README.md)也保留在包内。

可以用下面的命令直接运行离线测试。示例车由简单几何形状生成。实际显示需要自行接入车辆网格、轮胎接地、雨刮运动、遮雨查询和渲染管线。本包不含游戏程序、移植版代码、原作素材或存档，直接放入游戏目录不会生效。

## Build and test

From this directory use CMake 3.16 or later and a C++17 compiler. Install `glslangValidator` or `glslang` on PATH to build all ten shaders for Vulkan 1.1. Without it the CPU tests and audio demo still run.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
cd build
ctest -C Release --output-on-failure
```

- `rain_check` and `rain_scalar_check` run the same synthetic drive, including a wing over a deck, stationary rain, acceleration to 300 km/h, a jump, a tunnel, wiper pooling, wheel wells and two concurrent vehicles. The default build uses SIMD on x86-64. The second build forces the scalar path.
- `veil_check` tests the legacy effect. `audio_demo` writes a 17-second WAV in the build directory using the supplied CC0 banks.

These checks run without game files. They test simulation and draw planning on the CPU. Shader compilation does not measure frame rate or validate a host renderer.

## Modules

- [Vehicle water and mist](rain/README.md) covers geometry inputs, draw ranges, volume history, depth and optional full-precision noise caching. Start with [the procedural example](rain/example.hpp) or [the complete test](rain/verify.cpp).
- [Cloud shaders](clouds/) take host-supplied regional coverage, periodic noise, sun columns and scene inputs. They share a cloud clock and panorama mapping.
- [Rain mixer and sample credits](audio/README.md) describes the existing 1.4.20 audio module. The demo includes a parked car, acceleration, a tunnel and a second stop.

## Legacy veil (1.4.20)

This alternative remains available to existing integrations. Use only one mist renderer per vehicle to avoid drawing the water twice.

Fill the exterior grid in `veil.hpp` once for each body model. Use a right-handed frame with X forward and Z up. Store the highest exposed glass or body point in each cell, then call `measure()`. The samples use metres. Clear the destination vector once per frame and call `append` for each visible vehicle. Pass a rigid column-major transform, world velocity in metres per second, elapsed seconds, squared camera distance, a primary-view flag and a stable vehicle seed. Supply a shelter query in world coordinates. See `verify.cpp` for an example.

The veil travels according to distance. The blend rises from 5 to 54 m/s. It follows the shoulders and rear deck and separates at the trailing edge. The primary body uses at most 126 kernels. Each nearby vehicle uses up to 45. The small impact particles can use `outside()` to stay above the cached hull.

After compositing the glass, replay visible pane geometry into reversed depth with colour writes disabled. Draw the rain using that depth. Keep lens distortion in a separate pass. Subtract the camera origin from each veil position, negate alpha for the second vertex attribute and draw six vertices per instance with premultiplied blending. Use the same viewport origin and dimensions as the single-sample depth texture.
