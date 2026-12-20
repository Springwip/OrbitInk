#pragma once
template <typename... Args>
inline void settingsLogSink(const char*, const char*, const Args&...) {}
#define LOG_ERR(tag, ...) settingsLogSink(tag, __VA_ARGS__)
#define LOG_INF(tag, ...) settingsLogSink(tag, __VA_ARGS__)
#define LOG_DBG(tag, ...) settingsLogSink(tag, __VA_ARGS__)
