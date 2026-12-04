#include "platform/windows/performance/mini_task_manager_window.h"
#include "platform/windows/performance/performance_monitor.h"
#include "platform/windows/performance/performance_view.h"
#include "platform/windows/memory_trim.h"
#include "platform/windows/widget_ui/LumeWidgetMenu.h"
#include "platform/windows/widget_ui/native_widget_window.h"
#include "platform/windows/widget_ui/text_fit.h"
#include <psapi.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <windowsx.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cwctype>
#include <deque>
#include <iomanip>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace lume::platform::windows {
namespace {
constexpr int kPanelWidth = 296;
constexpr int kPanelHeight = 384;
constexpr std::size_t kTopProcesses = 6;
constexpr std::size_t kHistoryPoints = 24;
constexpr widget::Limits kPanelLimits{kPanelWidth, kPanelHeight, 260, 320, 420, 560};

constexpr UINT kCmdEndProcess = 101;
constexpr UINT kCmdEndProcessAdmin = 104;
constexpr UINT kCmdTrimMemory = 102;
constexpr UINT kCmdOpenTaskMgr = 103;
constexpr UINT_PTR kRefreshAfterKillTimer = 0x7d1;

struct ProcessGroup {
    std::wstring displayName;
    std::wstring lowerName;
    std::uint64_t bytes = 0;
    unsigned count = 0;
    std::vector<DWORD> pids;
    bool protectedSystem = false;
};

std::wstring ToLower(std::wstring text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](wchar_t ch) { return static_cast<wchar_t>(std::towlower(ch)); });
    return text;
}

bool IsProtectedSystemProcess(const std::wstring& lowerExe, DWORD pid) {
    if (pid <= 4 || pid == GetCurrentProcessId()) return true;
    static const wchar_t* kProtected[] = {
        L"system", L"registry", L"smss.exe", L"csrss.exe", L"wininit.exe",
        L"services.exe", L"lsass.exe", L"winlogon.exe", L"dwm.exe", L"svchost.exe",
        L"fontdrvhost.exe", L"memory compression", L"explorer.exe", L"msmpeng.exe",
        L"nissrv.exe", L"securityhealthservice.exe", L"lumeshell.exe", L"audiodg.exe",
        L"sihost.exe", L"taskhostw.exe", L"ctfmon.exe", L"runtimebroker.exe", L"conhost.exe"
    };
    for (const wchar_t* name : kProtected) {
        if (lowerExe == name) return true;
    }
    return false;
}

std::wstring StripExeSuffix(const std::wstring& name) {
    if (name.size() > 4) {
        const auto tail = ToLower(name.substr(name.size() - 4));
        if (tail == L".exe") return name.substr(0, name.size() - 4);
    }
    return name;
}

std::wstring FormatMemBytes(std::uint64_t bytes) {
    constexpr double kMiB = 1024.0 * 1024.0;
    constexpr double kGiB = 1024.0 * 1024.0 * 1024.0;
    std::wostringstream out;
    out.imbue(std::locale::classic());
    if (bytes >= static_cast<std::uint64_t>(kGiB)) {
        out << std::fixed << std::setprecision(1) << (static_cast<double>(bytes) / kGiB) << L" GB";
    } else {
        out << static_cast<std::uint64_t>(std::llround(static_cast<double>(bytes) / kMiB)) << L" MB";
    }
    return out.str();
}

std::vector<ProcessGroup> SampleTopProcesses(std::size_t limit) {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return {};
    std::map<std::wstring, ProcessGroup> groups;
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (entry.th32ProcessID <= 4) continue;
            HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, entry.th32ProcessID);
            if (!proc) proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID);
            if (!proc) continue;
            PROCESS_MEMORY_COUNTERS_EX pmc{};
            pmc.cb = sizeof(pmc);
            std::uint64_t bytes = 0;
            if (GetProcessMemoryInfo(proc, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
                bytes = pmc.WorkingSetSize;
            }
            CloseHandle(proc);
            if (bytes < 4ull * 1024 * 1024) continue;  // 忽略 4 MB 以下极小进程，减少抖动
            const std::wstring exeName(entry.szExeFile);
            const std::wstring key = ToLower(exeName);
            auto& g = groups[key];
            if (g.displayName.empty()) {
                g.displayName = StripExeSuffix(exeName);
                g.lowerName = key;
                g.protectedSystem = IsProtectedSystemProcess(key, entry.th32ProcessID);
            }
            if (IsProtectedSystemProcess(key, entry.th32ProcessID)) g.protectedSystem = true;
            g.bytes += bytes;
            ++g.count;
            g.pids.push_back(entry.th32ProcessID);
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);

    std::vector<ProcessGroup> ranked;
    ranked.reserve(groups.size());
    for (auto& kv : groups) ranked.push_back(std::move(kv.second));
    std::sort(ranked.begin(), ranked.end(),
              [](const ProcessGroup& a, const ProcessGroup& b) { return a.bytes > b.bytes; });
    if (ranked.size() > limit) ranked.resize(limit);
    return ranked;
}

// 温和整理当前用户有权限访问进程的空闲工作集（不关闭任何应用，仅回收未活跃页面）
std::uint64_t TrimIdleWorkingSets() {
    MEMORYSTATUSEX before{};
    before.dwLength = sizeof(before);
    GlobalMemoryStatusEx(&before);

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W entry{};
        entry.dwSize = sizeof(entry);
        const DWORD self = GetCurrentProcessId();
        if (Process32FirstW(snapshot, &entry)) {
            do {
                if (entry.th32ProcessID <= 4) continue;
                if (entry.th32ProcessID == self) {
                    TrimCurrentProcessMemory(true);
                    continue;
                }
                HANDLE proc = OpenProcess(PROCESS_SET_QUOTA | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID);
                if (!proc) continue;
                SetProcessWorkingSetSizeEx(proc, static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1), 0);
                CloseHandle(proc);
            } while (Process32NextW(snapshot, &entry));
        }
        CloseHandle(snapshot);
    }

    MEMORYSTATUSEX after{};
    after.dwLength = sizeof(after);
    GlobalMemoryStatusEx(&after);
    return after.ullAvailPhys > before.ullAvailPhys ? (after.ullAvailPhys - before.ullAvailPhys) : 0;
}

struct TerminateResult {
    unsigned killed = 0;
    unsigned denied = 0;
};

// 实时按可执行文件名查找进程及其后代子进程树并结束（例如结束 Weixin 时连带清理其附属 WeChatAppEx 后台）
TerminateResult TerminateProcessTreeByName(const std::wstring& lowerExe) {
    TerminateResult result;
    if (lowerExe.empty() || IsProtectedSystemProcess(lowerExe, 100)) return result;

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return result;
    struct ProcNode { DWORD pid; DWORD ppid; std::wstring lowerName; };
    std::vector<ProcNode> all;
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Process32FirstW(snapshot, &entry)) {
        do {
            all.push_back({entry.th32ProcessID, entry.th32ParentProcessID, ToLower(entry.szExeFile)});
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);

    const DWORD self = GetCurrentProcessId();
    std::vector<DWORD> targets;
    auto contains = [&](DWORD pid) {
        return std::find(targets.begin(), targets.end(), pid) != targets.end();
    };
    for (const auto& node : all) {
        if (node.lowerName == lowerExe && !IsProtectedSystemProcess(node.lowerName, node.pid) && node.pid != self) {
            if (!contains(node.pid)) targets.push_back(node.pid);
        }
    }
    // 展开所有非受保护的后代子进程
    bool expanded = true;
    while (expanded) {
        expanded = false;
        for (const auto& node : all) {
            if (node.pid == self || contains(node.pid) || IsProtectedSystemProcess(node.lowerName, node.pid)) continue;
            if (contains(node.ppid)) {
                targets.push_back(node.pid);
                expanded = true;
            }
        }
    }

    for (DWORD pid : targets) {
        HANDLE proc = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
        if (!proc) {
            if (GetLastError() == ERROR_ACCESS_DENIED) ++result.denied;
            continue;
        }
        if (TerminateProcess(proc, 1)) ++result.killed;
        else if (GetLastError() == ERROR_ACCESS_DENIED) ++result.denied;
        CloseHandle(proc);
    }
    return result;
}

void TerminateProcessAsAdmin(const std::wstring& exeName) {
    if (exeName.empty()) return;
    const std::wstring args = L"/F /T /IM \"" + exeName + L"\"";
    ShellExecuteW(nullptr, L"runas", L"taskkill.exe", args.c_str(), nullptr, SW_HIDE);
}

bool PtInRectF(WidgetRect r, float x, float y) {
    return x >= r.x && x <= r.x + r.width && y >= r.y && y <= r.y + r.height;
}

widget::Preferences DefaultRightEdgeBounds() {
    widget::Preferences prefs;
    prefs.enabled = true;
    prefs.frosted = false;
    prefs.locked = false;
    prefs.width = kPanelWidth;
    prefs.height = kPanelHeight;
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    const HMONITOR mon = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
    if (GetMonitorInfoW(mon, &info)) {
        UINT dpiX = 96, dpiY = 96;
        // 通过主窗口设备像素换算，避免依赖额外库
        if (HDC dc = GetDC(nullptr)) {
            dpiX = static_cast<UINT>(GetDeviceCaps(dc, LOGPIXELSX));
            dpiY = static_cast<UINT>(GetDeviceCaps(dc, LOGPIXELSY));
            ReleaseDC(nullptr, dc);
        }
        if (!dpiX) dpiX = 96;
        if (!dpiY) dpiY = 96;
        const int wPx = MulDiv(kPanelWidth, static_cast<int>(dpiX), 96);
        const int hPx = MulDiv(kPanelHeight, static_cast<int>(dpiY), 96);
        const int marginPx = MulDiv(18, static_cast<int>(dpiX), 96);
        const int workH = info.rcWork.bottom - info.rcWork.top;
        prefs.x = info.rcWork.right - wPx - marginPx;
        prefs.y = info.rcWork.top + std::max(marginPx, (workH - hPx) / 2 - MulDiv(16, static_cast<int>(dpiY), 96));
    } else {
        prefs.x = 1200;
        prefs.y = 140;
    }
    return prefs;
}
}  // namespace

struct MiniTaskManagerWindow::Impl {
    explicit Impl(HINSTANCE instance)
        : prefs(DefaultRightEdgeBounds()),
          window(instance, L"Lume 迷你任务管理器", kPanelLimits, MakePorts()),
          monitor([this] {
              const auto hwnd = target.load();
              if (hwnd && !pending.exchange(true) &&
                  !PostMessageW(hwnd, NativeWidgetWindow::UpdateMessage, 0, 0)) {
                  pending = false;
              }
          }) {}

    ~Impl() { Stop(); }

    WidgetRect TrimButtonRect(float w) const { return {w - 134.f, 12.f, 64.f, 22.f}; }
    WidgetRect TaskMgrButtonRect(float w) const { return {w - 64.f, 12.f, 50.f, 22.f}; }
    WidgetRect ProcessRowRect(float w, std::size_t index) const {
        return {14.f, 198.f + static_cast<float>(index) * 28.f, w - 28.f, 25.f};
    }
    WidgetRect KillButtonRect(float w, std::size_t index) const {
        const auto row = ProcessRowRect(w, index);
        return {row.x + row.width - 23.f, row.y + 2.5f, 21.f, 20.f};
    }

    float ActiveWidth() const { return drawnWidth > 1.f ? drawnWidth : static_cast<float>(prefs.width); }

    int HoveredProcessIndex(float w, float x, float y) const {
        for (std::size_t i = 0; i < processes.size(); ++i) {
            if (PtInRectF(ProcessRowRect(w, i), x, y)) return static_cast<int>(i);
        }
        return -1;
    }

    WidgetWindowPorts MakePorts() {
        WidgetWindowPorts ports{
            [this](WidgetCanvas& c, float w, float h) { Draw(c, w, h); },
            [this](WidgetAction action, const widget::Preferences& bounds) { OnAction(action, bounds); },
            [this] { OnDataUpdated(); },
            {}
        };
        ports.glass = false;          // 极低内存模式：原生自绘暗色半透明圆角卡片，不启动 WGC 玻璃
        ports.hoverPane = false;
        ports.showCloseButton = false;
        ports.canRefresh = true;
        ports.contentVisibilityChanged = [this](bool visible) {
            contentVisible = visible;
            monitor.SetActive(visible);
            if (!visible) TrimCurrentProcessMemory();
        };
        ports.interactiveAt = [this](float x, float y) {
            const float w = ActiveWidth();
            if (PtInRectF(TrimButtonRect(w), x, y) || PtInRectF(TaskMgrButtonRect(w), x, y)) return true;
            const int row = HoveredProcessIndex(w, x, y);
            if (row >= 0 && !processes[static_cast<std::size_t>(row)].protectedSystem &&
                PtInRectF(KillButtonRect(w, static_cast<std::size_t>(row)), x, y)) {
                return true;
            }
            return false;
        };
        ports.event = [this](HWND hwnd, UINT message, WPARAM wParam, LPARAM l) -> std::optional<LRESULT> {
            return HandleInput(hwnd, message, wParam, l);
        };
        ports.menu = [this](HWND owner, POINT point, const widget::Preferences&) {
            POINT client = point;
            ScreenToClient(owner, &client);
            const UINT dpi = GetDpiForWindow(owner) ? GetDpiForWindow(owner) : 96u;
            const float x = static_cast<float>(client.x) * 96.f / dpi;
            const float y = static_cast<float>(client.y) * 96.f / dpi;
            const int idx = HoveredProcessIndex(ActiveWidth(), x, y);
            contextProcess.reset();
            std::vector<LumeWidgetMenu::Action> actions;
            if (idx >= 0 && static_cast<std::size_t>(idx) < processes.size()) {
                const auto& proc = processes[static_cast<std::size_t>(idx)];
                if (!proc.protectedSystem) {
                    contextProcess = proc;
                    actions.push_back({L"结束 " + proc.displayName + L" 进程树（" + FormatMemBytes(proc.bytes) + L"）", kCmdEndProcess, true});
                    actions.push_back({L"以管理员强制结束 " + proc.displayName, kCmdEndProcessAdmin, true});
                    actions.push_back({L"", 0, true});
                }
            }
            actions.push_back({L"一键清理空闲内存", kCmdTrimMemory, true});
            actions.push_back({L"打开系统任务管理器", kCmdOpenTaskMgr, true});
            actions.push_back({L"", 0, true});
            actions.push_back({prefs.locked ? L"解锁位置" : L"锁定位置", 12, true});
            actions.push_back({L"关闭迷你任务管理器", 1, true});
            return LumeWidgetMenu::ShowItems(owner, point, actions, true);
        };
        ports.command = [this](UINT command, const widget::Preferences&) {
            if (command == kCmdEndProcess && contextProcess) {
                KillProcessAndFeedback(contextProcess->lowerName, contextProcess->displayName);
                contextProcess.reset();
            } else if (command == kCmdEndProcessAdmin && contextProcess) {
                TerminateProcessAsAdmin(contextProcess->lowerName);
                SetStatusToast(L"已请求管理员结束 " + contextProcess->displayName);
                if (window.Handle()) SetTimer(window.Handle(), kRefreshAfterKillTimer, 800, nullptr);
                contextProcess.reset();
            } else if (command == kCmdTrimMemory) {
                RunMemoryTrim();
            } else if (command == kCmdOpenTaskMgr) {
                OpenSystemTaskManager();
            }
        };
        return ports;
    }

    void KillProcessAndFeedback(const std::wstring& lowerExe, const std::wstring& displayName) {
        const auto res = TerminateProcessTreeByName(lowerExe);
        if (res.killed > 0) {
            SetStatusToast(L"已结束 " + displayName + L" (" + std::to_wstring(res.killed) + L")");
            RefreshProcessesNow();
            if (window.Handle()) SetTimer(window.Handle(), kRefreshAfterKillTimer, 400, nullptr);
        } else if (res.denied > 0) {
            SetStatusToast(L"权限不足，请右键选管理员结束");
        } else {
            SetStatusToast(displayName + L" 已退出");
            RefreshProcessesNow();
        }
    }

    void SetStatusToast(std::wstring text) {
        statusText = std::move(text);
        statusUntil = GetTickCount64() + 4500;
        if (window.Handle()) window.Paint();
    }

    void RunMemoryTrim() {
        const auto freed = TrimIdleWorkingSets();
        if (freed >= 1024ull * 1024) {
            SetStatusToast(L"已释放 " + FormatMemBytes(freed));
        } else {
            SetStatusToast(L"已整理空闲内存");
        }
        RefreshProcessesNow();
    }

    void OpenSystemTaskManager() {
        ShellExecuteW(nullptr, L"open", L"taskmgr.exe", nullptr, nullptr, SW_SHOWNORMAL);
    }

    void RefreshProcessesNow() {
        processes = SampleTopProcesses(kTopProcesses);
        lastProcessSample = GetTickCount64();
        if (window.Handle()) window.Paint();
    }

    std::optional<LRESULT> HandleInput(HWND hwnd, UINT message, WPARAM wParam, LPARAM l) {
        if (message == WM_TIMER && wParam == kRefreshAfterKillTimer) {
            KillTimer(hwnd, kRefreshAfterKillTimer);
            RefreshProcessesNow();
            return 0;
        }
        if (message == WM_CAPTURECHANGED) {
            pressedControl = PressedControl::None;
            pressedProcessLower.clear();
            pressedProcessDisplay.clear();
            return std::nullopt;
        }
        const UINT dpi = GetDpiForWindow(hwnd) ? GetDpiForWindow(hwnd) : 96u;
        const float w = ActiveWidth();
        if (message == WM_MOUSEMOVE) {
            const float x = static_cast<float>(GET_X_LPARAM(l)) * 96.f / dpi;
            const float y = static_cast<float>(GET_Y_LPARAM(l)) * 96.f / dpi;
            const bool nextTrim = PtInRectF(TrimButtonRect(w), x, y);
            const bool nextMgr = PtInRectF(TaskMgrButtonRect(w), x, y);
            const int nextRow = HoveredProcessIndex(w, x, y);
            const bool nextKill = nextRow >= 0 && !processes[static_cast<std::size_t>(nextRow)].protectedSystem &&
                                  PtInRectF(KillButtonRect(w, static_cast<std::size_t>(nextRow)), x, y);
            if (nextTrim != hoverTrim || nextMgr != hoverTaskMgr || nextRow != hoverRow || nextKill != hoverKill) {
                hoverTrim = nextTrim;
                hoverTaskMgr = nextMgr;
                hoverRow = nextRow;
                hoverKill = nextKill;
                window.Paint();
            }
            return std::nullopt;
        }
        if (message == WM_MOUSELEAVE) {
            if (hoverTrim || hoverTaskMgr || hoverRow != -1 || hoverKill) {
                hoverTrim = hoverTaskMgr = hoverKill = false;
                hoverRow = -1;
                window.Paint();
            }
            return std::nullopt;
        }
        if (message == WM_LBUTTONDOWN) {
            // 必须先拦截按钮区的左键按下事件，否则 NativeWidgetWindow 会直接发起 HTCAPTION 窗口拖动并吞掉 WM_LBUTTONUP
            const float x = static_cast<float>(GET_X_LPARAM(l)) * 96.f / dpi;
            const float y = static_cast<float>(GET_Y_LPARAM(l)) * 96.f / dpi;
            pressedControl = PressedControl::None;
            pressedProcessLower.clear();
            pressedProcessDisplay.clear();
            if (PtInRectF(TrimButtonRect(w), x, y)) {
                pressedControl = PressedControl::Trim;
                SetCapture(hwnd);
                return 0;
            }
            if (PtInRectF(TaskMgrButtonRect(w), x, y)) {
                pressedControl = PressedControl::TaskMgr;
                SetCapture(hwnd);
                return 0;
            }
            const int row = HoveredProcessIndex(w, x, y);
            if (row >= 0 && static_cast<std::size_t>(row) < processes.size()) {
                const auto& proc = processes[static_cast<std::size_t>(row)];
                if (!proc.protectedSystem && PtInRectF(KillButtonRect(w, static_cast<std::size_t>(row)), x, y)) {
                    pressedControl = PressedControl::Kill;
                    pressedProcessLower = proc.lowerName;
                    pressedProcessDisplay = proc.displayName;
                    SetCapture(hwnd);
                    return 0;
                }
            }
            return std::nullopt;
        }
        if (message == WM_LBUTTONUP && pressedControl != PressedControl::None) {
            const auto action = pressedControl;
            const auto targetLower = pressedProcessLower;
            const auto targetDisplay = pressedProcessDisplay;
            pressedControl = PressedControl::None;
            pressedProcessLower.clear();
            pressedProcessDisplay.clear();
            if (GetCapture() == hwnd) ReleaseCapture();

            const float x = static_cast<float>(GET_X_LPARAM(l)) * 96.f / dpi;
            const float y = static_cast<float>(GET_Y_LPARAM(l)) * 96.f / dpi;
            if (action == PressedControl::Trim && PtInRectF(TrimButtonRect(w), x, y)) {
                RunMemoryTrim();
            } else if (action == PressedControl::TaskMgr && PtInRectF(TaskMgrButtonRect(w), x, y)) {
                OpenSystemTaskManager();
            } else if (action == PressedControl::Kill && !targetLower.empty()) {
                // 只要松手还在该行右侧按钮区域附近就执行，避免 2 秒刷新重排导致误失效
                const int row = HoveredProcessIndex(w, x, y);
                if (row >= 0 && PtInRectF(KillButtonRect(w, static_cast<std::size_t>(row)), x, y)) {
                    KillProcessAndFeedback(targetLower, targetDisplay);
                }
            }
            return 0;
        }
        return std::nullopt;
    }

    void OnAction(WidgetAction action, const widget::Preferences& bounds) {
        if (action == WidgetAction::Close) {
            Stop();
            return;
        }
        if (action == WidgetAction::Lock) {
            prefs.locked = !prefs.locked;
            window.Configure(prefs);
            return;
        }
        if (action == WidgetAction::Bounds) {
            prefs.x = bounds.x;
            prefs.y = bounds.y;
            prefs.width = bounds.width;
            prefs.height = bounds.height;
            return;
        }
        if (action == WidgetAction::Refresh) {
            RefreshProcessesNow();
        }
    }

    void OnDataUpdated() {
        pending = false;
        if (stopped || !window.Handle()) return;
        sample = monitor.Latest();
        if (sample && sample->cpu && std::isfinite(*sample->cpu)) {
            cpuHistory.push_back(static_cast<float>(std::clamp(*sample->cpu, 0.0, 100.0)));
            while (cpuHistory.size() > kHistoryPoints) cpuHistory.pop_front();
        }
        const auto now = GetTickCount64();
        if (contentVisible && (!lastProcessSample || now - lastProcessSample >= 2000)) {
            processes = SampleTopProcesses(kTopProcesses);
            lastProcessSample = now;
        }
        if (!statusText.empty() && now >= statusUntil) statusText.clear();
        window.Paint();
    }

    void Draw(WidgetCanvas& c, float w, float h) {
        drawnWidth = w;
        const float radius = 20.f;
        // 卡片主底板：与底部 Dock / 左侧运行栏统一的 macOS 暗色半透明风格
        c.Rounded({0.f, 0.f, w, h}, radius, 0xffffff, .20f);
        c.Rounded({1.f, 1.f, std::max(1.f, w - 2.f), std::max(1.f, h - 2.f)}, radius - 1.f, 0x161922, .84f);
        if (h > 12.f && w > 16.f) {
            c.Rounded({2.f, 1.5f, std::max(1.f, w - 4.f), 42.f}, radius - 2.f, 0xffffff, .045f);
        }

        const auto s = sample.value_or(performance::Snapshot{});

        // 顶部标题与快捷按钮
        const std::uint32_t dotColor = (s.memory && *s.memory >= 85.0) ? 0xff7b72
                                     : (s.memory && *s.memory >= 75.0) ? 0xffb875
                                     : 0x79e6b3;
        c.Ellipse({15.f, 19.f, 7.f, 7.f}, dotColor, .95f);
        c.Text(L"任务管理器", {27.f, 13.f, 110.f, 20.f}, 12.5f, 0xffffff, .96f, true);

        const auto trimRect = TrimButtonRect(w);
        c.Rounded(trimRect, 7.f, hoverTrim ? 0x7dd3fc : 0xffffff, hoverTrim ? .26f : .11f);
        c.Text(L"清理内存", trimRect, 10.f, 0xffffff, hoverTrim ? 1.f : .88f, false, WidgetTextAlign::Center);

        const auto mgrRect = TaskMgrButtonRect(w);
        c.Rounded(mgrRect, 7.f, hoverTaskMgr ? 0xffffff : 0xffffff, hoverTaskMgr ? .24f : .11f);
        c.Text(L"完整 ↗", mgrRect, 10.f, 0xffffff, hoverTaskMgr ? 1.f : .84f, false, WidgetTextAlign::Center);

        // 2x2 核心硬件指标卡片区
        const float pad = 14.f, gap = 8.f;
        const float cardW = (w - pad * 2.f - gap) / 2.f;
        const float cardH = 58.f;
        const float row1Y = 44.f;
        const float row2Y = row1Y + cardH + gap;

        auto drawMetricCard = [&](float x, float y, const wchar_t* label, const std::wstring& valueText,
                                  const std::wstring& subText, std::optional<double> pct, std::uint32_t accent,
                                  bool drawSparkline) {
            c.Rounded({x, y, cardW, cardH}, 12.f, 0xffffff, .07f);
            c.Text(label, {x + 10.f, y + 7.f, 54.f, 15.f}, 10.5f, 0xffffff, .75f, true);
            c.Text(valueText, {x + 52.f, y + 5.f, cardW - 62.f, 20.f}, 15.f, 0xffffff, .96f, true, WidgetTextAlign::Right);
            if (drawSparkline && cpuHistory.size() >= 2) {
                const float gx = x + 10.f, gy = y + 27.f, gw = cardW - 20.f, gh = 13.f;
                c.Rounded({gx, gy, gw, gh}, 3.f, 0xffffff, .05f);
                const float step = gw / static_cast<float>(kHistoryPoints - 1);
                const std::size_t startIdx = kHistoryPoints - cpuHistory.size();
                for (std::size_t i = 1; i < cpuHistory.size(); ++i) {
                    const float x0 = gx + static_cast<float>(startIdx + i - 1) * step;
                    const float x1 = gx + static_cast<float>(startIdx + i) * step;
                    const float y0 = gy + gh - (cpuHistory[i - 1] / 100.f) * gh;
                    const float y1 = gy + gh - (cpuHistory[i] / 100.f) * gh;
                    c.Line(x0, y0, x1, y1, accent, .90f, 1.5f);
                }
            } else if (pct.has_value() && std::isfinite(*pct)) {
                const float ratio = static_cast<float>(std::clamp(*pct, 0.0, 100.0) / 100.0);
                c.Rounded({x + 10.f, y + 31.f, cardW - 20.f, 5.f}, 2.5f, 0xffffff, .14f);
                if (ratio > .01f) c.Rounded({x + 10.f, y + 31.f, (cardW - 20.f) * ratio, 5.f}, 2.5f, accent, .94f);
            }
            c.Text(FitText(c, subText, cardW - 20.f, 9.5f), {x + 10.f, y + 41.f, cardW - 20.f, 13.f},
                   9.5f, 0xffffff, .64f, false, WidgetTextAlign::Left);
        };

        const std::uint32_t memAccent = (s.memory && *s.memory >= 90.0) ? 0xff6b6b
                                      : (s.memory && *s.memory >= 80.0) ? 0xffb875
                                      : 0x79e6b3;
        drawMetricCard(pad, row1Y, L"CPU", PerformancePercent(s.cpu), L"实时处理器曲线", s.cpu, 0x58b3ff, true);
        drawMetricCard(pad + cardW + gap, row1Y, L"内存", PerformancePercent(s.memory), PerformanceMemory(s), s.memory, memAccent, false);
        drawMetricCard(pad, row2Y, L"GPU", PerformancePercent(s.gpu), L"图形引擎负载", s.gpu, 0xffb488, false);

        // 网络卡片（下载 + 上传）
        const float netX = pad + cardW + gap;
        c.Rounded({netX, row2Y, cardW, cardH}, 12.f, 0xffffff, .07f);
        c.Text(L"网络", {netX + 10.f, row2Y + 7.f, 48.f, 15.f}, 10.5f, 0xffffff, .75f, true);
        c.Text(L"↓ " + PerformanceSpeed(s.download), {netX + 10.f, row2Y + 23.f, cardW - 20.f, 15.f},
               10.5f, 0x7dd3fc, .94f, true);
        c.Text(L"↑ " + PerformanceSpeed(s.upload), {netX + 10.f, row2Y + 39.f, cardW - 20.f, 15.f},
               10.f, 0xc4b5fd, .88f, false);

        // 分隔线与进程表头
        c.Line(pad, 174.f, w - pad, 174.f, 0xffffff, .14f, 1.f);
        c.Text(L"内存占用排行 (Top 6)", {pad, 179.f, 160.f, 16.f}, 10.5f, 0xffffff, .76f, true);
        if (!statusText.empty()) {
            c.Text(FitText(c, statusText, 120.f, 10.f), {w - pad - 120.f, 179.f, 120.f, 16.f},
                   10.f, 0x79e6b3, .95f, true, WidgetTextAlign::Right);
        } else {
            c.Text(L"点 × 或右键结束", {w - pad - 110.f, 179.f, 110.f, 16.f},
                   9.5f, 0xffffff, .48f, false, WidgetTextAlign::Right);
        }

        // Top 6 进程行
        const std::uint64_t topBytes = !processes.empty() && processes.front().bytes > 0 ? processes.front().bytes : 1;
        for (std::size_t i = 0; i < processes.size(); ++i) {
            const auto& proc = processes[i];
            const auto row = ProcessRowRect(w, i);
            const bool hovered = static_cast<int>(i) == hoverRow;
            c.Rounded(row, 8.f, 0xffffff, hovered ? .13f : .045f);

            // 相对占比柔光条
            const float share = std::clamp(static_cast<float>(proc.bytes) / static_cast<float>(topBytes), 0.06f, 1.0f);
            const std::uint32_t barColor = proc.bytes >= 1024ull * 1024 * 1024 ? 0xffb875 : 0x58b3ff;
            c.Rounded({row.x + 2.f, row.y + row.height - 3.f, (row.width - 4.f) * share, 2.f}, 1.f, barColor, .58f);

            std::wstring title = proc.displayName;
            if (proc.count > 1) title += L" (" + std::to_wstring(proc.count) + L")";
            const bool canKill = !proc.protectedSystem;
            const float rightReserve = canKill ? 88.f : 64.f;
            c.Text(FitText(c, title, std::max(40.f, row.width - rightReserve - 10.f), 11.f),
                   {row.x + 9.f, row.y + 4.f, std::max(40.f, row.width - rightReserve - 10.f), 17.f},
                   11.f, 0xffffff, proc.protectedSystem ? .76f : .94f, false);

            const float memX = canKill ? (row.x + row.width - 86.f) : (row.x + row.width - 62.f);
            c.Text(FormatMemBytes(proc.bytes), {memX, row.y + 4.f, 56.f, 17.f},
                   10.5f, proc.bytes >= 1024ull * 1024 * 1024 ? 0xffcb8b : 0xdbeafe, .92f, true, WidgetTextAlign::Right);

            if (canKill) {
                const auto kill = KillButtonRect(w, i);
                const bool killHot = hovered && hoverKill;
                c.Rounded(kill, 5.f, killHot ? 0xef4444 : 0xffffff, killHot ? .88f : hovered ? .20f : .08f);
                c.Text(L"×", kill, 12.f, 0xffffff, killHot ? 1.f : hovered ? .95f : .58f, true, WidgetTextAlign::Center);
            }
        }
        if (processes.empty()) {
            c.Text(L"正在采样进程占用...", {pad, 240.f, w - pad * 2.f, 20.f}, 11.f, 0xffffff, .55f, false, WidgetTextAlign::Center);
        }
    }

    bool Start() {
        stopped = false;
        if (!window.Configure(prefs) || !window.Start()) return false;
        target = window.Handle();
        processes = SampleTopProcesses(kTopProcesses);
        lastProcessSample = GetTickCount64();
        if (!monitor.Start()) {
            Stop();
            return false;
        }
        window.Paint();
        return true;
    }

    void Stop() {
        stopped = true;
        target = nullptr;
        monitor.Stop();
        pending = false;
        sample.reset();
        cpuHistory.clear();
        processes.clear();
        window.Stop();
    }

    widget::Preferences prefs;
    NativeWidgetWindow window;
    PerformanceMonitor monitor;
    std::atomic<HWND> target{nullptr};
    std::atomic_bool pending{false};
    std::optional<performance::Snapshot> sample;
    std::deque<float> cpuHistory;
    std::vector<ProcessGroup> processes;
    std::optional<ProcessGroup> contextProcess;
    ULONGLONG lastProcessSample = 0;
    std::wstring statusText;
    ULONGLONG statusUntil = 0;
    enum class PressedControl { None, Trim, TaskMgr, Kill };
    PressedControl pressedControl = PressedControl::None;
    std::wstring pressedProcessLower;
    std::wstring pressedProcessDisplay;
    float drawnWidth = static_cast<float>(kPanelWidth);
    bool contentVisible = true;
    bool hoverTrim = false, hoverTaskMgr = false, hoverKill = false;
    int hoverRow = -1;
    bool stopped = false;
};

MiniTaskManagerWindow::MiniTaskManagerWindow(HINSTANCE instance)
    : impl_(std::make_unique<Impl>(instance)) {}
MiniTaskManagerWindow::~MiniTaskManagerWindow() = default;
bool MiniTaskManagerWindow::Start() { return impl_->Start(); }
void MiniTaskManagerWindow::Stop() { impl_->Stop(); }
bool MiniTaskManagerWindow::Running() const { return impl_->window.Handle() != nullptr && impl_->monitor.Running(); }
HWND MiniTaskManagerWindow::Handle() const { return impl_->window.Handle(); }
}  // namespace lume::platform::windows
