#pragma once
template <typename... Args>
inline void logSink(const Args&...) {}
#define LOG_ERR(...) logSink(__VA_ARGS__)
#define LOG_INF(...) logSink(__VA_ARGS__)
#define LOG_DBG(...) logSink(__VA_ARGS__)
