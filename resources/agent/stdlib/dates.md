## dates

Proleptic Gregorian YYYY-MM-DD, years 0001..9999. Dates are days since 1970-01-01. Timestamps are Unix seconds, strict YYYY-MM-DDTHH:MM:SSZ or ±HH:MM up to 14:00. Format UTC. No leap seconds, fractions or local timezone. Month addition clamps. ISO durations use whole seconds (days, hours, minutes, seconds).

```text
(date_parse str) -> result i64 str  ; Gregorian YYYY-MM-DD to days since 1970-01-01
(date_format i64) -> result str str  ; canonical YYYY-MM-DD
(date_add_days i64 amount:i64) -> result i64 str  ; checked day addition
(date_add_months i64 amount:i64) -> result i64 str  ; clamp to the last day of the target month
(date_diff_days i64 i64) -> result i64 str  ; left minus right
(date_weekday i64) -> result i64 str  ; Monday=1 through Sunday=7
(date_is_leap_year year:i64) -> result bool str  ; Gregorian year 1..9999
(timestamp_parse str) -> result i64 str  ; ISO timestamp with explicit offset or Z to Unix seconds
(timestamp_format i64) -> result str str  ; UTC with Z
(timestamp_date i64) -> result i64 str  ; UTC day since epoch
(date_at_utc i64) -> result i64 str  ; UTC midnight, Unix seconds
(timestamp_add_seconds i64 amount:i64) -> result i64 str
(timestamp_diff_seconds i64 i64) -> result i64 str  ; left minus right
(timestamp_parse_offset str) -> result i64 str  ; explicit numeric ISO offset required
(duration_parse str) -> result i64 str  ; ISO whole seconds
(duration_format i64) -> result str str  ; signed ISO duration
(timestamp_add_duration i64 i64) -> result i64 str
(date_month_length year:i64 month:i64) -> result i64 str  ; days in month
(timestamp_parts i64) -> result [i64] str  ; UTC year, month, day, hour, minute, second
(date_from_parts year:i64 month:i64 day:i64) -> result i64 str  ; days since epoch
```

Types and argument labels describe positions, not named arguments. Call with values as in the core guide.

Examples:
```text
(date_parse "1970-01-01") => (ok 0)
```
