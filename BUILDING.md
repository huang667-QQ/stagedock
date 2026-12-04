# StageDock 从源码构建说明

本项目仅支持在 **Windows x64** 环境下构建（产出为 Windows x64 原生程序）。

---

## 1. 环境准备

| 工具 | 推荐版本 | 说明 |
| :--- | :--- | :--- |
| Windows | Windows 10 / 11 x64 | 运行与目标平台 |
| Visual Studio 2022 / Build Tools | MSVC v143（14.4x） | 需勾选“使用 C++ 的桌面开发”工作负载（含 Windows SDK、C++ CMake 工具） |
| Windows SDK | 10.0.26100.0 或相近版本 | 需包含 C++/WinRT 头文件，窗口材质与系统捕获模块依赖此 SDK |
| CMake | >= 3.28 | 仓库提供 `native-rebuild/CMakePresets.json` |
| Ninja | >= 1.11 | 推荐随 Build Tools 安装或独立配置 |
| PowerShell | Windows PowerShell 5.1 或 PowerShell 7 | 用于执行构建与打包脚本 |
| Node.js（可选） | 20.x / 22.x / 24.x | 仅运行 `native-rebuild/ui/tests/` 前端单元测试时需要 |

> 首次执行 CMake 配置时，构建脚本会自动从 NuGet 拉取固定版本的 Microsoft WebView2 SDK（`1.0.2903.40`）并校验 SHA-256，需要网络畅通；拉取后缓存在 `build-artifacts/dependencies/` 下。

---

## 2. 一键构建（推荐）

在仓库根目录打开安装了 MSVC/CMake/Ninja 环境的终端（如 **x64 Native Tools Command Prompt for VS 2022**），运行：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build-lite.ps1 -DeployPortable
```

该脚本会自动开启低内存轻量宏 `-DLUME_LITE_LOW_MEMORY=ON` 并编译主程序与辅助组件，完成后将可运行文件部署至 `dist\StageDock\` 目录（主程序为 `StageDock.exe`）。

---

## 3. 手动 CMake 构建与运行测试

如需分步编译或运行单元测试：

```bat
chcp 65001
cd native-rebuild
cmake --preset windows-release -DLUME_LITE_LOW_MEMORY=ON
cmake --build --preset windows-release --target LumeShell
```

编译产物位于 `build-artifacts/native-rebuild/release/`：
- `LumeShell.exe`：StageDock 主程序（便携打包时重命名为 `StageDock.exe`）
- 辅助组件与运行时：`LumeLauncher.exe`、`LumeIconHost.exe`、`LumeMinimizeHost64.exe`、`LumeMinimizeHook64.dll`、`lume-mpv-stream.dll`、`WebView2Loader.dll`、`ui/`、`taskbar-runtime/`、`wallpaper-runtime/`

### 运行单元测试

```bat
cd ..\build-artifacts\native-rebuild\release
ctest --output-on-failure -R "^(lume-taskbar-session-test|lume-dock-model-test|lume-dock-interaction-test|lume-source-boundaries-test|lume-wallpaper-catalog-library-test|lume-performance-view-test|lume-performance-runtime-test|lume-ui-integrity-test)$"
```

> 说明：部分依赖真实桌面窗体或显卡合成的 UI 测试在无头（Headless）CI 环境下可能会跳过或失败，上述核心回归测试集合已在桌面环境下验证通过。
