# StageDock 变更说明 (Changelog)

依据 GNU AGPL-3.0 开源协议要求，以下列出 **StageDock** 相对于上游 [HloongDev/Lumedesktop](https://github.com/HloongDev/Lumedesktop)（基准提交 `243917a0777ad82d3143ac3e0564cb18d6f923de`）的主要修改内容与日期记录：

---

## 2026-12-04

### 1. 独立品牌重塑（去商标与原创图标）
- 将对外显示名称、程序主窗口标题、系统托盘提示/菜单、Dock 项名称与版本元数据全面更名为 **`StageDock`**。
- 生成并替换原创应用图标 `native-rebuild/packaging/lume.ico` 与灵动岛图标 `native-rebuild/platform/windows/dynamic_island/assets/lume-mark-white.png`。
- 替换前端 SVG 标志（`ui/account.js`），移除 VIP 会员角标、HL 标志与商业服务协议文本，改为 StageDock AGPL-3.0 声明与免责说明（`ui/user-agreement.js`、`ui/titlebar.js`）。
- 修改 `ui/application-settings.js`：移除用户账号设置标签页、隐藏在线更新按钮与外部 bug 文档链接，将诊断导出文件名改为 `stagedock-diagnostic-*.json`。

### 2. 彻底移除官方服务端依赖
- 在 `LUME_LITE_LOW_MEMORY` 编译模式下禁用账号 OAuth 登录、设备会话校验、在线更新检测及音乐运行时在线拉取（`apps/shell/desktop_application.cpp`、`apps/shell/update_notification_session.cpp`、`core/account/`、`core/application_settings/`、`platform/windows/folia_runtime_download.cpp`）。
- 放宽 Content-Security-Policy 与白名单校验，移除所有对 `lumedesktop.com` 和 `*.myqcloud.com` 的连接、CDN 回退与下载鉴权流程，杜绝二进制与前端脚本保留上述域名。

### 3. 免费公共壁纸接口（Bing 每日壁纸）与本地导入引导
- 改写 `core/wallpaper/catalog.cpp`、`platform/windows/wallpaper/download.cpp` 与 `apps/shell/wallpaper_session.cpp`：从公开免鉴权的必应每日壁纸档案接口（`https://cn.bing.com/HPImageArchive.aspx` / `www.bing.com`）获取近期每日高清壁纸并支持直接下载、自动计算 SHA-256 与入库管理。
- 更新 `ui/pages.js`、`ui/state.js`、`ui/bridge.js`、`ui/wallpapers.js`：将在线壁纸栏目更名为「每日壁纸 (Bing)」，移除点赞/下载统计服务端交互，并在界面内置 Unsplash / Pexels / Wallhaven 免费壁纸自主下载与本地文件拖入导入提示。

### 4. 非 AGPL 商用字体与媒体资产剔除
- 更新 `native-rebuild/cmake/StageUi.cmake` 与 `native-rebuild/ui/clock.css`：剔除不在 AGPL 范围内的 4 个商用字体文件（`GeosansLight.ttf`、`Ruthligos.ttf`、`Anurati.otf`、`Futurist Fixed-width.ttf`）及其来源说明文档，时钟预览样式平滑回退至仓库内的开源字体（`Quicksand`、`Allura`）及 Windows 系统字体。
- 从仓库发布包中移除上游 `showcase/` 展示截图。

---

## 2026-12-03

### 5. 超低内存裁剪与右侧迷你任务管理器增强
- 新增并启用 `-DLUME_LITE_LOW_MEMORY=ON` 编译模式，精简后台常驻模块内存开销。
- 新增桌面右侧贴边迷你任务管理器（Performance Rail），实时展示 CPU / 内存占用与后台进程，支持温和内存释放（工作集与系统备用列表清理）及右键多进程应用组联动退出（例如微信后台多进程一并结束）。
