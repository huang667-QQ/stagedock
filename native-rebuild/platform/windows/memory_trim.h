#pragma once
#include <windows.h>
#include <atomic>

namespace lume::platform::windows {

// 温和释放当前进程的空闲堆与工作集（带 1500ms 节流防抖，避免频繁缺页抖动）
inline void TrimCurrentProcessMemory(bool force = false) noexcept {
    static std::atomic<ULONGLONG> lastTrimAt{0};
    const ULONGLONG now = GetTickCount64();
    const ULONGLONG prev = lastTrimAt.load(std::memory_order_relaxed);
    if (!force && prev != 0 && now - prev < 1500) return;
    lastTrimAt.store(now, std::memory_order_relaxed);
    HeapCompact(GetProcessHeap(), 0);
    SetProcessWorkingSetSizeEx(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1), 0);
}

// 释放指定子进程（如暂停中的 mpv.exe）的空闲工作集
inline void TrimChildProcessMemory(HANDLE process) noexcept {
    if (!process || process == INVALID_HANDLE_VALUE) return;
    SetProcessWorkingSetSizeEx(process, static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1), 0);
}

}  // namespace lume::platform::windows
