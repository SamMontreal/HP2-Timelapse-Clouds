# Vehicle weather 1.4.20 · 独立天气模块

本目录包含区域体积云着色器、车身雨雾模拟和车内雨声混音器。它们是供开发者集成的源代码。解压到普通 HP2 游戏目录不会自动启用雨天效果。此目录不含游戏程序、移植版代码、原作贴图或玩家数据。

The C++17 modules run without the game. The GLSL programs target Vulkan 1.1. Rendering in a game requires a compatible host renderer. This source release includes no prebuilt game runtime.

## Vehicle mist

Fill the exterior grid in `veil.hpp` once for each body model. Use a right-handed frame with X forward and Z up. Store the highest exposed glass or body point in each cell, then call `measure()`. The samples use metres. Clear the destination vector once per frame and call `append` for each visible vehicle. Pass a rigid column-major transform, world velocity in metres per second, elapsed seconds, squared camera distance, a primary-view flag and a stable vehicle seed. Supply a shelter query in world coordinates. See `verify.cpp` for an example.

The veil travels according to distance. The blend rises from 5 to 54 m/s. It follows the shoulders and rear deck and separates at the trailing edge. The primary body uses at most 126 kernels. Each nearby vehicle uses up to 45. The small impact particles can use `outside()` to stay above the cached hull.

After compositing the glass, replay visible pane geometry into reversed depth with colour writes disabled. Draw the rain using that depth. Keep lens distortion in a separate pass. Subtract the camera origin from each veil position, negate alpha for the second vertex attribute and draw six vertices per instance with premultiplied blending. Use the same viewport origin and dimensions as the single-sample depth texture.

## Build checks

```sh
c++ -std=c++17 -O2 verify.cpp -o verify
./verify
glslc --target-env=vulkan1.1 veil.vert -o veil.vert.spv
glslc --target-env=vulkan1.1 veil.frag -o veil.frag.spv
glslc --target-env=vulkan1.1 clouds/cloud_cache.frag -o cloud_cache.spv
glslc --target-env=vulkan1.1 clouds/cloud_light.frag -o cloud_light.spv
glslc --target-env=vulkan1.1 clouds/cloud_ground.frag -o cloud_ground.spv
```

The cloud shaders take host-supplied regional coverage, periodic noise, sun columns and scene inputs. They share the same cloud clock and panorama mapping. No retail textures are bundled.

The [audio module](audio/README.md) renders a 17-second WAV demonstrating a parked car, acceleration, a tunnel and a second stop. It includes credits for the three CC0 recordings.
