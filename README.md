# StageDock

**StageDock** 是一款面向 Windows 11 的超轻量、低内存 macOS 风格桌面美化与效率工具，基于开源项目 [HloongDev/Lumedesktop](https://github.com/HloongDev/Lumedesktop)（AGPL-3.0）深度裁剪与重制。

项目彻底移除了所有原版服务端依赖、账号登录体系与在线更新检查，并将内置在线壁纸源切换为**免费公开的必应（Bing）每日壁纸接口**，同时支持本地图片/动态视频壁纸自由导入。

---

## 核心特性

- **macOS 风格桌面体验**：原生 Win32 + DirectComposition 玻璃拟态底部 Dock 栏、顶部菜单栏、灵动岛（Dynamic Island）状态胶囊、桌面组件与圆角化细节。
- **右侧迷你任务管理器（Performance Rail）**：常驻桌面右侧的轻量资源监视面板，实时显示 CPU / 内存占用与进程列表，支持一键释放备用内存与进程工作集、右键精准结束后台进程（含多进程应用组）。
- **超低内存模式（Lite Low-Memory）**：默认精简后台常驻模块，在保持流畅桌面动效与 Dock 交互的同时显著降低内存占用。
- **零服务端 · 纯本地运行**：
  - 无账号登录、无商业会员限制、无遥测上报、无后台更新检测请求。
  - 所有配置、待办与本地壁纸库均保存在本机。
- **每日壁纸 + 本地壁纸自由导入**：
  - 内置 **Bing 每日壁纸**（支持近 8 天高清摄影图免费浏览与下载，无需登录或 API Key）。
  - 支持将本地 **MP4 / WebM 动态壁纸** 或 **JPG / PNG 静态高清壁纸** 直接拖入壁纸库或通过文件选择导入。

---

## 壁纸自己下载与导入指南

由于 StageDock 完全免费且不维护任何收费壁纸服务器，除内置的 **Bing 每日壁纸** 外，你可以通过以下免费公开图库自行下载高质量壁纸并导入：

| 资源站点 | 适用类型 | 特点说明 |
| :--- | :--- | :--- |
| **Bing 每日壁纸**（软件内直连） | 4K/1080p 静态摄影 | 软件内置「每日壁纸 (Bing)」栏目，打开即可一键下载应用 |
| [Unsplash](https://unsplash.com) | 高清静态摄影 | 免费免版税高分辨率壁纸，适合直接下载 JPG 后导入 |
| [Pexels](https://www.pexels.com) | 静态图片 + 短视频 | 提供大量免费高清竖屏/横屏壁纸与 MP4 动态视频片段 |
| [Wallhaven](https://wallhaven.cc) | 桌面壁纸社区 | 分辨率筛选丰富（2K / 4K / 超宽屏），下载后可直接拖入 |

**导入方式**：
1. 打开 StageDock 壁纸管理页面，切换到本地/已下载列表。
2. 直接将下载好的 `.jpg`、`.png`、`.mp4` 或 `.webm` 文件拖拽到窗口内，或点击导入按钮选择本地文件。
3. 支持随时打开设置中的「壁纸下载目录」直接管理文件。

---

## 快速开始（便携版）

1. 下载 Release 中的 `StageDock-v1.0.0-win64-portable.zip` 并解压到任意英文路径目录。
2. 双击运行 `StageDock.exe` 即可启用 macOS 风格 Dock、顶部栏与右侧任务管理器。
3. 如需完全退出并立即恢复 Windows 原生任务栏与桌面图标，请运行目录内的 **`退出并恢复任务栏.bat`**（或右键系统托盘图标选择「退出 StageDock」）。

---

## 从源码构建（Windows x64）

### 环境要求
- Windows 10 / Windows 11 (x64)
- Visual Studio 2022（MSVC v143）或 LLVM/Clang + Windows SDK
- CMake >= 3.28、Ninja
- PowerShell 5.1 / 7+

### 编译命令
仓库根目录下提供了 `build-lite.ps1` 构建脚本，或可直接在 `native-rebuild/` 下使用 CMake Preset 编译：

```powershell
cd native-rebuild
cmake --preset windows-release -DLUME_LITE_LOW_MEMORY=ON
cmake --build --preset windows-release --target LumeShell
```

编译产物位于 `build-artifacts/native-rebuild/release/LumeShell.exe`（在便携打包时重命名为 `StageDock.exe`）。

---

## 开源协议与商标声明

- 本项目遵循 **GNU Affero General Public License v3.0 (AGPL-3.0)** 开源协议，完整条款见 [LICENSE](LICENSE)。
- 上游衍生来源：[HloongDev/Lumedesktop](https://github.com/HloongDev/Lumedesktop)。
- 根据 AGPL-3.0 第 7 条（Additional Terms）与商标合规要求：
  - 本项目已移除全部上游品牌标识、Logo 图标、VIP 标识、`lumedesktop.com` 服务端接口以及对外展示中的 `Lume` / `LumeDesktop` 商标字样，以 **`StageDock`** 作为独立开源分支品牌发布（部分内部辅助可执行程序与 DLL 沿用原开源工程文件名，仅用于内部调用，不作为对外品牌展示）。
  - 本项目已剔除上游仓库中不兼容 AGPL-3.0 的第三方商业字体（`GeosansLight.ttf`、`Ruthligos.ttf`、`Anurati.otf`、`Futurist Fixed-width.ttf`），具体依赖、源码版本溯源与变更记录见 [THIRD-PARTY.md](THIRD-PARTY.md)、[SOURCE-REVISION.md](SOURCE-REVISION.md) 与 [CHANGES.md](CHANGES.md)。
- **商标免责声明**：本项目为独立开源项目，与 **Apple Inc.**、**Microsoft Corporation** 及上游原项目运营方无任何隶属、赞助或官方授权关系；`macOS`、`Dynamic Island`、`Windows`、`Bing` 等名称均归其各自权利人所有，本说明中仅作桌面风格与功能接口描述。
