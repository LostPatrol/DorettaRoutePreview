# Doretta Route Preview / 掘进机路线预览

![Doretta Route Preview](docs/cover.png)

A Deep Rock Galactic mod for Escort Duty. While Doretta drives, golden chevrons flow along the next 15 metres of her planned route. They show through nearby rock and disappear at stops. Hold Tab for the full remaining route on the Terrain Scanner.

执勤护送中，朵蕾妲发车后，金色箭头会沿车前约 15 米的规划路线流动。近处隔着岩壁也能看见，停车时自动隐藏。箭头跟随路线起伏，可能悬空或穿入岩石。按住 Tab 可在地形扫描仪上查看剩余路线。

![Cave view / 洞穴实机画面](docs/cave.png)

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
