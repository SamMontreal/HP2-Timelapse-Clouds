# Vehicle water and mist 1.4.32

## 最小接入

使用右手坐标，车头为 +X，上方为 +Z。每辆车提供自己的外壳三角面、车窗标记、车轮接地信息和雨刮边缘。先调用 `prepare()`，每个模拟步调用 `step()`。各车可以并行计算，全部完成后按固定顺序打包。用 `Cover::covered` 查询世界坐标上的遮雨情况。进入隧道时继续推进模拟，保留车身残水。

代码示例生成带尾翼、车窗、轮拱和双雨刮的测试车，输出 CPU 实例和 GPU 调度数据。项目需自行提供渲染器、车辆资源、车轮与雨刮动画，以及远处的路面喷雾。测试示例不依赖原游戏。

## First frame

```cpp
#include "rain/example.hpp"

int main() {
    using namespace weather::rain;
    auto car = weather::example::makeVehicle(1);
    Input state;
    Picture picture;
    VolumeClock clock;
    for (int tick = 0; tick < 60; ++tick) {
        weather::example::drive(state, tick, 40.f);
        car->step(state);
        picture.pack({car.get()}, {state.pose[12] - 5.f, 0.f, 2.f});
        clock.plan(picture, car->clock);
        // Upload fields, submit clock.commands, then draw picture.instances.
    }
    return picture.instances.empty() ? 1 : 0;
}
```

The complete [test drive](verify.cpp) shows the vehicle inputs, tunnel transition and a two-worker replay. The example produces data only. No Vulkan device, game assets, particle textures or window system are required to run it.

## Simulation contract

- Include `rain/passes.hpp` from the weather root. Keep one `Vehicle(stableId, meshId)` per car on the heap. Use consistent floating-point options and the same `WEATHER_SCALAR` setting in all translation units. Build without fast math. Use `/fp:precise` or `-ffp-contract=off` to minimise arithmetic differences.
- Supply the exterior with `addTriangle(a,b,c,glass)`. Use local metres around a road-level origin, +X forward, +Z up. Keep each coordinate within ±12 m and use at most 24,000 non-degenerate faces. Include upward surfaces above 0.24 m. Keep separate geometry for the wing and the deck. Mark glass explicitly. Call `prepare()` once before scheduling any jobs. Create a new instance when the mesh changes.
- Supply a column-major rigid pose, world velocity in m/s, camera distance in metres and `dt` in seconds. Zero preserves the last picture. Split time steps longer than 0.1 s. Use a stable, distinct `slot` in 0–15 for each visible volume and set `primary` for the focus car. Effects fade with distance and are cleared at 160 m or when the vehicle is tipped too far over.
- Each wheel takes a local hub, radius, width, wet-road state, soil flag and contact state. A measured world contact and a local wheel rotation are optional. `airborne` disables fresh tyre intake. For each active blade, supply 25 points from the inner end to the tip in vehicle space each step. The host draws the actual blade.
- Run this simulation during rain. An optional `Cover` answers a read-only world-space query for shelter. Keep it alive until the jobs join. Under cover, continue stepping so existing film can drain. A null query means open sky.
- Give each worker prepared neighbouring shapes and an immutable pose snapshot. Never step the same instance concurrently. After all workers join, pack the vehicles in stable order. Call `VolumeClock::plan` once per simulation time in seconds. Keep one clock for each independent GPU history. Reset it if that history is lost.

## Volume compute

Upload each `Picture::fields` entry's `grid` at Z = `slot`. Each cell stores surface height, two slopes and water feed. A slot owns a 48 × 24 × 20 wind volume and a 96 × 48 × 40 water volume. The 16 slots form a 2 × 2 × 4 atlas. Bind [fluid28.comp](fluid28.comp) at descriptor set 0.

| Binding | 3D image | Format | Extent | Access |
| --- | --- | --- | --- | --- |
| 0 | Surface grid | RGBA32F | 96 × 48 × 16 | Sampled |
| 1 | Previous water | RGBA16F | 192 × 96 × 160 | Sampled |
| 2 | Current wind | RGBA16F | 96 × 48 × 80 | Sampled |
| 3 | Same current wind | RGBA16F | 96 × 48 × 80 | Storage |
| 4, 5 | Pressure scratch A and B | RGBA16F | 96 × 48 × 80 | Storage |
| 6 | Current water | RGBA16F | 192 × 96 × 160 | Storage |
| 7 | Previous wind | RGBA16F | 96 × 48 × 80 | Sampled |

Use linear filtering, clamp-to-edge addressing and mip level zero for the 3D samplers. Check device support for image formats, storage, sampling and linear filtering. Use suitable image layouts, for example GENERAL for the compute images. Synchronise uploads and previous-frame reads before writing any resource again.

Execute `clock.commands` in order. For each command, bind wind and water pair `output` for current data and `output ^ 1` for previous data. Use `job` as specialization constant 0, push `data` (128 bytes) and dispatch `x, y, z` workgroups. At `barrierAfter`, make writes visible to the next compute pass and order reads before overwrites. The sequence includes forces, curl, confinement, divergence, eight pressure iterations, projection and transport. A frame may contain more than one sequence. Sample water pair `clock.index` after a compute-to-fragment barrier. A paused frame can reuse that pair without new commands.

## Graphics

Use [vehicle.vert](vehicle.vert) with [vehicle.frag](vehicle.frag). Supply three per-instance `vec4` attributes at locations 0–2 with a 48-byte stride. Use triangle lists, no culling, no depth writes, manual depth testing in the shader and premultiplied blending (ONE, ONE_MINUS_SRC_ALPHA). The camera push block is `Camera` (112 bytes). Supply a camera-relative reversed-depth clip transform, elapsed seconds in `eyeTime.w`, viewport XY and size in pixels, `motion.z` for scene refraction and `motion.w = 1` for the fluid pass.

- Set 0 binding 0 reads single-sample reversed depth. Composite glass first, then write visible pane depth with colour writes off. This prevents spray showing through a window. Set 0 binding 2 reads a separate scene-colour copy for refraction.
- Set 2 binding 0 samples the current water atlas. Leave set 1 empty. Finish uploading and computing before drawing. Use the same viewport origin and dimensions for colour and depth.
- Use `picture.instances` unchanged. For `vkCmdDraw`, let `V = volumes`, `D = detail`, `I = impacts` and `M = marks`. Skip empty ranges. The first vertex selects the impact geometry.

| Pass | Vertex count | Instance count | First vertex | First instance |
| --- | ---: | ---: | ---: | ---: |
| Volume | 6 | V | 0 | 0 |
| Surface details | 6 | D | 0 | V |
| Airborne beads | 18 | I | 6 | V + D |
| Contact marks | 6 | M | 0 | V + D + I |

## Optional noise cache

The default fragment shader computes procedural noise directly. To cache its lattice, allocate a 2304 × 4096 RGBA32F 2D image (144 MiB). Keep full precision. Run [lattice32.comp](lattice32.comp) with the storage image at set 0 binding 0. For each `picture.windows` entry push one `Work` (64 bytes) and dispatch 36 × 64 × 1 workgroups. Insert a compute-to-fragment barrier and bind the sampled image at graphics set 3 binding 0.

Use [vapor_lattice.frag](vapor_lattice.frag) **only on the volume range**. Keep the direct shader for all remaining ranges. If `picture.cached` is false, the device lacks resources or arithmetic equivalence is uncertain, skip the cache and use the direct shader for every range. Compare both paths with the same input on the target device before enabling caching by default.
