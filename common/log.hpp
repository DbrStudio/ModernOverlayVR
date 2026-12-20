#pragma once

namespace edmo {
// Each backend supplies its own log sink.
void log(const char *format, ...) noexcept __attribute__((format(printf, 1, 2)));
} // namespace edmo
