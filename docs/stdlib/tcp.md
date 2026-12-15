# Native loopback TCP applications

`build --server` links a separate Linux x86-64 TCP launcher. It is not an HTTP
implementation and is unrelated to `serve --manifest` (stdio MCP). The program
has the CLI entry type `F main args:[str]->i64`. Each accepted connection gets
one invocation, independent of every other client. No compiler at runtime.

```sh
bin/apodexis build examples/filecopy.apx --server -o ./echo-server
./echo-server --bind 127.0.0.1 --port 0
```

The receipt identifies `tcp-v1`. Use a fresh output path. Supply byte budgets
at launch, not at build time. The listener prints
one JSON line on stdout with `address` and the kernel-assigned `port`. With the
reported port, a TCP client can send any bytes and read them back immediately.
The copy example keeps reading until the client half-closes its write side.

## Operator contract

Both `--bind 127.0.0.1` and `--port N` are mandatory. Only decimal port 0
(dynamic) or 1024–65535 is permitted. No hostnames, wildcard binds, inherited
listeners, TLS or remote access. Keep stdin/stdout/stderr open for startup.
Missing, repeated, unknown or out-of-range launcher options fail before bind.
Invalid options exit 64; launch/bind failures exit 71. Put UTF-8 arguments
for the handler after `--`; they cannot change the grant. Never pass secrets.

| Option | Default | Range |
| --- | ---: | ---: |
| `--workers` | 4 | 1–32 |
| `--connections` | omitted | worker count through 256 |
| `--timeout-ms` | 5000 | 1–30000 |
| `--max-input-bytes` | 1048576 | 1–8388608 |
| `--max-output-bytes` | 1048576 | 1–8388608 |

Before reporting readiness, the supervisor starts `--workers` isolated,
resource-limited processes. Each is already filtered and waits for a single
assignment on a private Unix socket. Only the supervisor holds the listener.
It sends two references to the same accepted stream; the worker closes its
bootstrap socket before any guest code runs. The only bootstrap receive is
restricted to descriptor 3, which is then permanently absent. No client
shares a used process: replace each worker after completion, timeout or trap.

Without `--connections`, `--workers` is the hard connection limit and a
handler may speak first. With **explicit** `--connections N`, use a client-first
protocol: the parent polls accepted sockets for initial readability without
consuming bytes, admitting up to N total waiting and assigned streams. A silent
socket uses no worker. Maintain up to `--workers` prewarmed replacements,
never more than N total children. After assignment a stream has its own
single-use process until exit. A nonblocking read or write under backpressure
waits for a readiness event on that descriptor, not a retry timer. Thus more
than `--workers` handlers may be active. This trades processes and memory for
concurrency, not a constant-size thread pool. Choose N for local memory and
process limits. The original wall deadline includes time in the pending set;
peer activity does not renew it. Do not select this mode for server greetings.

The single-threaded parent waits for socket readiness, child exits and stop
signals. At capacity it stops accepting until a slot is free; queued clients
can still wait in the kernel backlog. The wall deadline starts at acceptance,
not at TCP handshake. On SIGINT or SIGTERM the parent closes the listener,
stops and reaps active children, and exits. In-flight responses can be cut short.
The parent keeps one stream descriptor per worker for teardown. At worker exit
it half-closes the write side, discards at most 128 KiB already queued without
blocking, then closes the stream. It never interprets or logs those bytes.

## Worker contract

Each forked worker gets only the connected stream on descriptors 0 and 1;
stderr is discarded, and neither the listener nor the broker is available.
The normal kernel filter and worker OS and memory ceilings apply, with
10,000,000 fuel per connection. Local CLI/JSON execution and MCP permissions
are unchanged. `cli_read` returns short reads, an empty array on EOF, or
`err` when the input budget is exhausted. `cli_write` and `cli_print` share
one output budget. An over-budget call returns 74 without sending a prefix;
earlier writes cannot be undone. `cli_error` is not sent to the peer. A trap,
deadline or disconnect ends that worker, not the listener. Protocol framing,
validation, routing and response bytes belong in `.apx` code.

This experimental profile is for local development. Loopback is not client
authentication. Other local users and browser pages may reach a local port;
keep private data and privileged actions off unauthenticated routes. No shared
application state, generic socket handles, public binding or HTTP conformance
is implied. From a source checkout run `make test-tcp-server` (Python 3).

## Optional read-only asset snapshot

`--asset-root DIR` on the server executable grants its program access to every
regular file in a dedicated public directory. Keep credentials and private
files elsewhere. The operator must control the tree and keep it stable during
startup. A worker calls `(asset_read "images/mark.svg")` for a
`result [i64] str`. A missing or non-exact key returns `asset_not_found`;
without the grant (including ordinary CLI, JSON, tests and MCP) the result is
`capability_denied`. This is not a path API. HTTP routing, MIME selection and
public mount rules belong to the application.

The supervisor reads bytes before binding and closes all file and directory
handles. Files are immutable for the lifetime of the process, not live-reloaded.
Restart to pick up edits. Limits: 256 entries including directories, eight levels
of nested directories, 511 bytes per relative key, 512 KiB per file, 8 MiB total.
Components use ASCII letters, numbers, underscores, dots and dashes with no
leading dot. Hidden entries, links, nested mounts, non-regular files, unreadable
files and exceeded limits fail startup. Requires Linux openat2 and /proc/self/fd.
The worker's syscall policy and normal output and memory budgets still apply.
