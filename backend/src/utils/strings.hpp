#pragma once
#include <string>
#include <string_view>
#include <optional>

// ── URL helpers ─────────────────────────────────────────────────────────────

std::string url_decode(const std::string &src);

// ── String normalization helpers ───────────────────────────────────────────

std::string to_lower_ascii(std::string s);
std::string trim_ascii(std::string s);

// Makes text that may contain untrusted input safe for one log line: control
// characters (CR, LF, ESC, ...) become \xNN escapes and the result is capped
// at max_bytes (cut at a UTF-8 boundary, "..." appended).
std::string sanitize_for_log(std::string_view text, size_t max_bytes = 300);

// ── HTTP status text ────────────────────────────────────────────────────────

const char *status_text(int code);

// ── Date formatting (German) ────────────────────────────────────────────────

std::string format_date_long_de(const std::string &iso_date);
std::string format_date_short_de(const std::string &iso_date);
// Invalid dates or results outside 0001-01-01..9999-12-31 have no value.
std::optional<std::string> shift_iso_date(const std::string &iso_date, int days);
