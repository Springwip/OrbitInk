#pragma once
template <typename... Args>
inline void legacyLogSink(const char*, const char*, const Args&...) {}
#define LOG_ERR(tag, ...) legacyLogSink(tag, __VA_ARGS__)
#define LOG_INF(tag, ...) legacyLogSink(tag, __VA_ARGS__)
#define LOG_DBG(tag, ...) legacyLogSink(tag, __VA_ARGS__)
