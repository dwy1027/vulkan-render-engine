#include "core/log.hpp"

#include <cstdio>
#include <mutex>

namespace vre {
namespace {
LogLevel g_level = LogLevel::Info;
int g_errors = 0;
std::mutex g_mu;

void vlog(LogLevel level, const char* tag, const char* fmt, va_list args) {
  if (static_cast<int>(level) < static_cast<int>(g_level)) {
    return;
  }
  std::lock_guard<std::mutex> lock(g_mu);
  std::fprintf(stderr, "[%s] ", tag);
  std::vfprintf(stderr, fmt, args);
  std::fprintf(stderr, "\n");
  if (level == LogLevel::Error) {
    ++g_errors;
  }
}
}  // namespace

void log_set_level(LogLevel level) { g_level = level; }

void log_info(const char* fmt, ...) {
  va_list args;
  va_start(args, fmt);
  vlog(LogLevel::Info, "info", fmt, args);
  va_end(args);
}

void log_warn(const char* fmt, ...) {
  va_list args;
  va_start(args, fmt);
  vlog(LogLevel::Warn, "warn", fmt, args);
  va_end(args);
}

void log_error(const char* fmt, ...) {
  va_list args;
  va_start(args, fmt);
  vlog(LogLevel::Error, "error", fmt, args);
  va_end(args);
}

int log_error_count() { return g_errors; }
void log_reset_errors() { g_errors = 0; }

}  // namespace vre
