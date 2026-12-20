#pragma once
// Arguments are still evaluated so the scan's log-only locals stay "used".
template <typename... Args>
inline void deviceScanLogSink(const char*, const char*, const Args&...) {}
#define LOG_ERR(tag, ...) deviceScanLogSink(tag, __VA_ARGS__)
#define LOG_INF(tag, ...) deviceScanLogSink(tag, __VA_ARGS__)
#define LOG_DBG(tag, ...) deviceScanLogSink(tag, __VA_ARGS__)
