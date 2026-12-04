#pragma once
#include <windows.h>
#include <memory>

namespace lume::platform::windows {
// 贴在桌面右侧的极低内存纯原生迷你任务管理器：
// 复用 PerformanceMonitor 显示 CPU/内存/GPU/网速，并按程序名聚合显示 Top 6 内存占用进程；
// 支持一键温和清理空闲内存、点击唤起系统任务管理器、右键/点 × 结束高占用程序；
// 当窗口被普通应用或全屏游戏遮挡时自动休眠停止采样，CPU 占用接近 0%。
class MiniTaskManagerWindow final {
public:
    explicit MiniTaskManagerWindow(HINSTANCE instance);
    ~MiniTaskManagerWindow();
    MiniTaskManagerWindow(const MiniTaskManagerWindow&) = delete;
    MiniTaskManagerWindow& operator=(const MiniTaskManagerWindow&) = delete;

    bool Start();
    void Stop();
    bool Running() const;
    HWND Handle() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}  // namespace lume::platform::windows
