# 源码衍生来源说明 (Source Revision)

- **项目名称**：StageDock
- **当前版本**：v1.0.0 / v1.0.1
- **上游仓库**：[HloongDev/Lumedesktop](https://github.com/HloongDev/Lumedesktop)（GNU AGPL-3.0）
- **上游公开版本**：1.1.5
- **上游基准提交（Git Commit）**：
  - `243917a0777ad82d3143ac3e0564cb18d6f923de`（上游提交时间：`2026-12-01 02:57:05 +0800`，基于 `1.1.5` 客户端源码提交 `69e0f845e961e98418aa1ef852da5c18a49bacb7` 演进）
- **StageDock 分支快照日期**：`2026-12-04`
- **构建特性**：默认启用低内存轻量裁剪编译标志 `-DLUME_LITE_LOW_MEMORY=ON`

## 合规裁剪摘要

相比上游快照，StageDock 已明确移除：
1. 上游 `Lume` / `LumeDesktop` 商标、HL 图标标志与 VIP 身份标识；
2. `lumedesktop.com`、`*.myqcloud.com` 账号鉴权、在线更新与官方壁纸 CDN/统计接口；
3. 4 个非 AGPL 授权范围内的商用时钟字体（`GeosansLight.ttf`、`Ruthligos.ttf`、`Anurati.otf`、`Futurist Fixed-width.ttf`）与上游展示媒体（`showcase/`）。

详细改动清单请见 [CHANGES.md](CHANGES.md)，所有保留与剔除的第三方组件清单请见 [THIRD-PARTY.md](THIRD-PARTY.md)。
