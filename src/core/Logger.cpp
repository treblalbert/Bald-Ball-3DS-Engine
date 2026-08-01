#include <three_ds_engine/core/Logger.hpp>

#include <iostream>

namespace tdse {

void log(LogLevel level, std::string_view message) {
    constexpr const char* labels[] = {"DEBUG", "INFO", "WARN", "ERROR"};
    std::clog << '[' << labels[static_cast<unsigned int>(level)] << "] " << message << '\n';
}

} // namespace tdse
