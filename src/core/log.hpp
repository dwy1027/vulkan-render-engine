#pragma once

#include <cstdarg>
#include <string>

namespace vre {

enum class LogLevel { Info, Warn, Error };

void log_set_level(LogLevel level);
void log_info(const char* fmt, ...);
void log_warn(const char* fmt, ...);
void log_error(const char* fmt, ...);
int log_error_count();
void log_reset_errors();

}  // namespace vre
