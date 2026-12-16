# Doretta Route Preview / 掘进机路线预览

![Doretta Route Preview](docs/cover.png)

A Deep Rock Galactic mod for Escort Duty. Open the Terrain Scanner after Doretta starts driving to see moving golden chevrons along her planned path. The arrows point in the direction of travel and disappear at stops.

在执勤护送任务中，朵蕾妲发车后按住 Tab 打开地形扫描仪。金色箭头沿原版规划路线向前流动，已经走过的路段自动收起。停车时隐藏，重新发车后恢复。

![Doretta’s route on the Terrain Scanner / 掘进机路线实机演示](docs/route.gif)

## Installation / 安装

- Import the ZIP into MintCat or MINT and apply it. The package contains a single Pak. No UE4SS, JavaScript, custom DLL or Molly Route Preview installation is required.
- 将 ZIP 导入 MintCat 或 MINT 并应用。单人只需自己安装。联机时请房主和需要查看路线的队友安装同一版。只装在客机上无法显示路线。

The cover shows the Terrain Scanner with MK4c installed. MK4c is optional.

封面使用了 MK4c 的地形扫描仪画面。无需安装 MK4c 也能显示路线。

## Build / 构建

Use Windows, PowerShell 7.4+, Unreal Engine 4.27.2 and the Visual Studio C++ toolchain. Run `pwsh -File scripts/Build-Pak.ps1` from this directory. The package is written to `dist/`.

## Credits

Based on the Terrain Scanner mesh technique in [Molly Route Preview](https://github.com/LostPatrol/MollyRoutePreview) and the public [FSD template](https://github.com/HatsuEcho/FSD-Template). Released under the MIT license.
