# 第三方组件与许可声明 (Third-Party Notices)

**StageDock** 是基于 [HloongDev/Lumedesktop](https://github.com/HloongDev/Lumedesktop) 的独立开源衍生分支，整体依据 **GNU Affero General Public License v3.0 (AGPL-3.0)** 发布（完整条款见根目录 [LICENSE](LICENSE)）。

本文件仅列明 StageDock **实际保留** 的第三方开源/可再分发组件及其许可，以及相对于上游仓库 **已明确移除** 的专有/商业资产。

---

## 一、著佐权（Copyleft）与核心组件（实际保留）

| 组件 | 开源许可 | 位置 / 说明 |
| :--- | :--- | :--- |
| **Lumedesktop 原生桌面引擎核心** | AGPL-3.0 | 仓库核心源码 `native-rebuild/` |
| **TranslucentTB 2026.1** | GPL-3.0 | `native-rebuild/vendor/taskbar-runtime/2026.1/`（Windows 任务栏核心独立进程）。上游源码提交 `322e2b7395a51975150126276308b415970e080b`，补丁 `lume-taskbar-core.patch`，许可原文与署名见同目录 `LICENSE.md`、`NOTICE.md` |
| **mpv（含 FFmpeg、libplacebo）** | GPL-2.0+ / LGPL | 便携发布包内 `wallpaper-runtime/mpv.exe`（独立子进程调用）。版本参考：mpv `v0.41.0-724-g71ebd0840`、FFmpeg `N-124864-gf8af47b64`、libplacebo `v7.365.0`。上游源码获取地址：https://github.com/mpv-player/mpv 、https://ffmpeg.org 、https://code.videolan.org/videolan/libplacebo |
| **Folia Major（界面着色器与背景资源）** | AGPL-3.0 | `native-rebuild/ui/music-visualizers/`、`ui/music-effects/reference/`、`ui/music-background/`、`ui/music-material/`；源码与清单保存在各子目录 `source/`、`licenses/` 及 `manifest.json`（注：StageDock 低内存版已禁用在线音乐后端适配器运行时下载） |
| **Mineradio（星河粒子着色器与几何）** | GPL-3.0 | 经 Folia 移植：`native-rebuild/ui/music-effects/reference/`、`ui/music-visualizers/vendor/` |
| **组件菜单、颜色选择器、位置编辑器** | GPL | `native-rebuild/platform/windows/widget_ui/`（源码及许可详见同目录 `LICENSE`、`SOURCES.md`） |

---

## 二、宽松许可组件（实际保留）

| 组件 | 许可 | 位置 / 许可文件 |
| :--- | :--- | :--- |
| **nlohmann/json** | MIT | `native-rebuild/vendor/nlohmann/`，许可见 `native-rebuild/licenses/nlohmann-json-LICENSE.txt` |
| **miniz 3.0.2** | MIT | `native-rebuild/vendor/miniz/`（`LICENSE`、`SOURCES.md`） |
| **dr_flac 0.13.3** | Public Domain / MIT-0 | `native-rebuild/vendor/dr-flac/`，许可见 `native-rebuild/licenses/dr-flac-LICENSE.txt` |
| **lunar-javascript 1.7.7** | MIT | 许可见 `native-rebuild/licenses/lunar-javascript-LICENSE.txt` |
| **OpenCC 数据 / opencc-js** | Apache-2.0 / MIT | 许可见 `native-rebuild/licenses/opencc-data-LICENSE.txt`、`opencc-js-LICENSE.txt` |
| **Three.js / PixiJS / React / framer-motion / TailwindCSS**（保留的 UI 着色器与交互组件代码） | MIT / ISC / BSD-3 | 各对应子目录 `licenses/` |
| **Tiptap / ProseMirror / marked / KaTeX** | MIT | `native-rebuild/ui/vendor/notes-editor/licenses/`、`notes-math/` |
| **ybouane/liquidglass、iyinchao/liquid-glass-studio** | MIT | `native-rebuild/platform/windows/material/` |
| **macos-minimize-animation（Windhawk 模组）** | MIT | `native-rebuild/platform/windows/minimize_animation/` |
| **lucide / Feather** | ISC / MIT | UI 界面图标 |
| **Font Awesome Free 7.1.0 图标** | CC BY 4.0 | 署名见 `native-rebuild/ui/assets/sources/` |
| **Allura、Quicksand 字体** | SIL OFL 1.1 | `native-rebuild/ui/assets/fonts/` |

---

## 三、微软组件与运行时依赖

| 组件 | 许可与说明 |
| :--- | :--- |
| **Microsoft Edge WebView2 SDK** | `WebView2Loader.dll`，遵循随包附带的 `WebView2-LICENSE.txt` 与 `WebView2-NOTICE.txt` |
| **Visual C++ 运行库** | 位于 `vendor/taskbar-runtime/`，遵循同目录 `MSVC-RUNTIME-LICENSE.docx` |
| **Microsoft.VCLibs / Microsoft.UI.Xaml.2.8** | 位于 `vendor/taskbar-runtime/2026.1/*/frameworks/`，遵循 `WINUI-LICENSE.txt` 与 `FRAMEWORKS-SOURCES.md` |

---

## 四、相对上游已彻底移除的专有 / 非 AGPL 资产

为保证自由分发的合规性与零商标风险，以下上游文件或功能已从 StageDock 发布构建与 GitHub 源码包中 **移除或禁用**：
1. **非 AGPL 商用字体**：`GeosansLight.ttf`、`Ruthligos.ttf`、`Anurati.otf`、`Futurist Fixed-width.ttf` 及对应的 `Welfare.md`、`Mond.md`、`Inside Dream.md` 说明文件（`ui/clock.css` 已改为回退至开源字体与系统字体）。
2. **上游品牌资产与商业在线服务**：`Lume` / `LumeDesktop` 对外标识与图标、VIP 徽章、`lumedesktop.com` 与 `*.myqcloud.com` 账号、更新、统计及壁纸 CDN 服务；音乐在线运行时打包与下载已从便携构建与分发包中剔除。

---

## 五、公共壁纸数据源说明

- **Bing 每日壁纸（`https://cn.bing.com/HPImageArchive.aspx` / `www.bing.com`）**：用户主动浏览与下载的公开免鉴权每日图片接口，所获取图片版权归各自摄影师与微软必应所有，仅限个人桌面壁纸学习欣赏使用。
