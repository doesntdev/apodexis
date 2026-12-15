# Dates and timestamps (opcodes 100–119)

Pure Gregorian calendar and ISO-duration helpers. No timezone database, locale, system clock, or host capability is used. All date values use signed days since `1970-01-01`; timestamp values use signed Unix seconds. The calendar is proleptic Gregorian for years `0001` through `9999` (no year zero). Parsing is byte-strict: no whitespace, shortened fields, fractions, leap seconds, or trailing data.

Date parsers, arithmetic, conversions, and formatters that can reject their input return `result T str`. Successful values use `ok`; invalid syntax, unsupported dates, and checked overflow return `err "invalid ISO date/time"`. No operation silently wraps arithmetic.

| Opcode | Name | Signature | Behavior |
|---:|---|---|---|
| 100 | `date_parse` | `str -> result i64 str` | Strict `YYYY-MM-DD` to epoch days. |
| 101 | `date_format` | `i64 -> result str str` | Epoch days to canonical `YYYY-MM-DD`. |
| 102 | `date_add_days` | `i64, i64 -> result i64 str` | Checked day addition; result must remain in supported calendar years. |
| 103 | `date_add_months` | `i64, i64 -> result i64 str` | Calendar-month addition. If the target month is shorter, clamp to its final day (Jan 31 + 1 month -> last day of February). |
| 104 | `date_diff_days` | `i64, i64 -> result i64 str` | First epoch-day value minus second. Both inputs must be supported dates. |
| 105 | `date_weekday` | `i64 -> result i64 str` | ISO weekday number: Monday=1 … Sunday=7. |
| 106 | `date_is_leap_year` | `i64 -> result bool str` | Gregorian leap-year rule; input year must be 1..9999. |
| 107 | `timestamp_parse` | `str -> result i64 str` | Strict `YYYY-MM-DDTHH:MM:SSZ` or numeric offset `±HH:MM`; returns UTC epoch seconds. |
| 108 | `timestamp_format` | `i64 -> result str str` | Epoch seconds to canonical UTC `YYYY-MM-DDTHH:MM:SSZ`. |
| 109 | `timestamp_date` | `i64 -> result i64 str` | UTC epoch-day containing the timestamp; negative seconds use floor division. |
| 110 | `date_at_utc` | `i64 -> result i64 str` | Midnight UTC seconds for an epoch-day. |
| 111 | `timestamp_add_seconds` | `i64, i64 -> result i64 str` | Checked timestamp addition; result must remain in supported years. |
| 112 | `timestamp_diff_seconds` | `i64, i64 -> result i64 str` | First timestamp minus second, checked. |
| 113 | `timestamp_parse_offset` | `str -> result i64 str` | Same timestamp grammar as 107 but requires a numeric `±HH:MM` offset (rejects `Z`). |
| 114 | `duration_parse` | `str -> result i64 str` | Strict whole-second ISO subset: optional `-`, then `P`, ordered day component and optional `T` with ordered hour/minute/second components. Examples: `P3D`, `PT2H5M`, `-P1DT2S`. Years, calendar months, weeks, fractions, plus sign and empty durations are rejected; the parsed signed-seconds range is full `i64`, including `INT64_MIN`. |
| 115 | `duration_format` | `i64 -> result str str` | Canonical signed ISO duration, e.g. `93784 -> "P1DT2H3M4S"`; zero is `PT0S`. |
| 116 | `timestamp_add_duration` | `i64, i64 -> result i64 str` | Checked addition of whole duration seconds, bounded to supported timestamp years. |
| 117 | `date_month_length` | `i64, i64 -> result i64 str` | Gregorian month length for `(year, month)`. |
| 118 | `timestamp_parts` | `i64 -> result [i64] str` | UTC `[year, month, day, hour, minute, second]`. |
| 119 | `date_from_parts` | `i64, i64, i64 -> result i64 str` | Checked `(year, month, day)` to epoch days. |

Numeric offsets are bounded to `±14:00`, with minutes `00..59` for offsets below 14 hours; `14` hours requires `:00`. Seconds are `00..59`; timestamps have second precision only. An offset-normalized instant outside years 0001..9999 is rejected. ISO timestamps use uppercase `T` and `Z` only.

`examples/stdlib/dates.apx` converts an ISO timestamp string to UTC. For example, `1970-01-01T01:00:00+01:00` produces `ok` with `1970-01-01T00:00:00Z`. The embedded tests cover pre-epoch behavior, leap years, offsets, invalid dates, durations and checked boundaries.
