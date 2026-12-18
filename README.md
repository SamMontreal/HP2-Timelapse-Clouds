# HP2 Timelapse Clouds

[下载独立天气源码 1.4.32 / Weather ZIP](https://github.com/SamMontreal/HP2-Timelapse-Clouds/archive/refs/heads/weather-v1.4.32.zip) · [接入与测试 / Build guide](weather/README.md) · [换挡仪表 1.8.8 / ShiftLight](https://github.com/SamMontreal/HP2-ShiftLight) · [下载仪表更新器 / HUD updater](https://github.com/SamMontreal/HP2-Timelapse-Clouds/archive/refs/heads/auto-update.zip)

## 中文

**天气 1.4.32** 加入车身和玻璃上的液滴汇流、雨刮积水与释放、轮拱内的水雾，以及随车速和气流运动的体积雾。进隧道后停止接收新雨，车身残水逐渐排走。多车可并行计算，可选的全精度噪声缓存用于减少重复计算。包内保留体积云着色器和[随车速变化的雨声](weather/audio/README.md)。

这是供开发者接入的 C++17 和 Vulkan 着色器源码。查看[编译与接入说明](weather/README.md)。解压到游戏目录不会自动启用天气效果。此下载不含游戏数据、原车模型或修改后的 0.17 程序。

**更新器 1.0.1 只安装和更新换挡仪表，保留已有的体积云和存档。** 旧版用户首次请从新解压的文件夹运行 HP2-UpdateAndPlay.exe，选择已有 speed.exe 和 data 的游戏目录。之后可运行游戏目录中的同名程序。若已安装体积云，仍可从原入口启动。

## English

**Weather 1.4.32** models water running over bodywork and glass, wiper pooling and release, wet wheel arches and advected mist. Shelter stops new rain while existing water drains. The module supports parallel vehicle updates and an optional full-precision noise cache. The ZIP also contains the cloud shaders and [speed-sensitive rain audio](weather/audio/README.md).

The [source package](weather/README.md) requires a C++17 host with a compatible renderer and audio integration. Copying it into a game directory will not activate the effects. It includes no modified 0.17 runtime, retail models or game data.

The [public updater](updater/README.md) installs ShiftLight only and leaves existing cloud installations intact. When upgrading from 1.0.0, first run HP2-UpdateAndPlay.exe from the newly extracted bundle. Choose the directory containing your existing speed.exe and data folder.

[中文历史版本说明](README.zh-CN.md) · [Earlier cloud releases](README.en.md)
