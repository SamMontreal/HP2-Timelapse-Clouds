# HP2 Timelapse Clouds

[独立天气模块 1.4.20 / Weather source](weather/README.md) · [换挡仪表 1.8.8 / ShiftLight](https://github.com/SamMontreal/HP2-ShiftLight) · [下载仪表更新器 / HUD updater](https://github.com/SamMontreal/HP2-Timelapse-Clouds/archive/refs/heads/auto-update.zip)

## 中文

1.4.20 公开的是可独立编译的体积云着色器、车身雨雾模拟和雨声混音器。车速越高，薄雾越贴着车顶和两侧向后延伸。停车时可听见轻微的雨水流淌，车辆移动后保留密集的拍打声。详见[天气模块](weather/README.md)及[雨声说明与素材署名](weather/audio/README.md)。

这些模块需要兼容的渲染和音频接口。仓库不提供修改后的 0.17 游戏程序或游戏数据。下载源码直接覆盖游戏目录不会启用云雨效果。

**更新器 1.0.1 只安装和更新换挡仪表，保留已有的体积云和存档。** 旧版用户首次请从新解压的文件夹运行 HP2-UpdateAndPlay.exe，选择已有 speed.exe 和 data 的游戏目录。之后可运行游戏目录中的同名程序。若已安装体积云，仍可从原入口启动。

## English

The 1.4.20 source release contains standalone Vulkan cloud shaders, vehicle mist simulation and a speed-sensitive rain mixer. It needs a compatible renderer and audio host. No modified 0.17 runtime or game data is distributed here.

The [public updater](updater/README.md) installs ShiftLight only and leaves existing cloud installations intact. When upgrading from 1.0.0, first run HP2-UpdateAndPlay.exe from the newly extracted bundle. Choose the directory containing your existing speed.exe and data folder.

[中文历史版本说明](README.zh-CN.md) · [Earlier cloud releases](README.en.md)
