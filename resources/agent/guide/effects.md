# Host effects

Default `run`, source tests, verification, authoring MCP and saved tools run ungranted. Expect `err "capability_denied"`; separate this ordinary result from traps. Never put credentials, host paths or policy grants into generated source. An operator selects a policy outside the program. There is no arbitrary command, socket or database API.

- For local CLI `run --capabilities`, v1 allows scoped file, environment, clock, entropy and exact HTTP GET access; v2 adds constrained requests; v3 adds hybrid HTTPS policy and optional named encryption grants. Not every distribution includes the optional helpers. HTTP status is data on completed requests. Never assume redirects or host access.
- v4 is CLI-only: a dedicated `chunk_root` **or** operator-fixed read-only SQLite queries, not both or any earlier grants. Send JSON as a string via `json_encode`: `fs_read_chunk` needs relative `path`, byte `offset`, `bytes`; advance by returned UTF-8 byte length, empty means EOF. `sqlite_query` needs `query` (name) and `params` (object); no caller SQL or database path. Requires the optional SQLite CLI.
- `serve --manifest` exposes separately approved applications, not authoring tools. Grants/limits are fixed by the operator. It does not enable v4 or application key operations.

Signatures: `apodexis://stdlib/effects`. For exact HTTP and key envelopes read `apodexis://spec/stdlib`. A signature does not imply permission.
