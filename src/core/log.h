#pragma once
#include <cstddef>
#include <string>
#include <vector>

namespace rune::core {

void log_open(const std::string& path);
void log_close();

void log_info(const std::string& msg);
void log_warn(const std::string& msg);
void log_error(const std::string& msg);

// B8: Editor-Logansicht. Die letzten Logzeilen (Ringpuffer, begrenzt) mit
// Schwere-Filter lesen: 0 = alle, 1 = Warnungen + Fehler, 2 = nur Fehler.
std::vector<std::string> log_recent(int min_level = 0);
std::size_t log_buffer_size();
void log_clear_buffer();

} // namespace rune::core
