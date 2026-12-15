# Apodexis MCP client setup

## Build the local server

From the repository root, build the standalone native C server and its pinned QBE backend:

```bash
make
```

Configure clients with the resulting **absolute** path ending in
`bin/apx-mcp`, for example
`/absolute/path/to/apodexis/bin/apx-mcp`. The native build is the
supported client path. By default the executable takes no arguments, needs no `PATH`
wrapper, and reserves stdout exclusively for newline-delimited JSON-RPC.
To enable persistent tools, see the [library setup](tool-library.md).

## Hermes Agent

For a new entry, use `hermes mcp add apodexis -- /absolute/path/to/apodexis/bin/apx-mcp`.
The corresponding stdio settings look like this:

```yaml
mcp_servers:
  apodexis:
    command: "/absolute/path/to/apodexis/bin/apx-mcp"
    args: []
    timeout: 130
    connect_timeout: 10
    supports_parallel_tool_calls: false
```

The standalone server dispatches requests serially; each native
compilation/execution subprocess has a finite 30-second bound. A compile-plus-run
call can include multiple subprocesses, so prefer a finite 130-second client tool
timeout rather than treating 30 seconds as the whole-call deadline. Verify
the entry with:

```bash
hermes mcp test apodexis
```

For an existing server, keep its arguments (especially `--library`) and tool
filters. Install the complete new kit alongside the old one, then use
`hermes config set mcp_servers.apodexis.command /absolute/path/to/apodexis/bin/apx-mcp`
and verify with `hermes mcp get apodexis --probe --json`.

If the session still has the previous tool list, run `/reload mcp`. When discovery succeeds,
Hermes utility wrappers expose the server's reference resources. Apodexis advertises
no prompts.

## Claude Desktop

In Claude Desktop's local MCP configuration, use this manual local-server
form, then restart Desktop:

```json
{
  "mcpServers": {
    "apodexis": {
      "command": "/absolute/path/to/apodexis/bin/apx-mcp",
      "args": []
    }
  }
}
```

This is the manual JSON configuration form for a local stdio server. It is
distinct from the newer Extensions UI and its packaged `.mcpb` installation
path; this guide does not claim that the Extensions UI accepts a raw binary.
Apodexis requires no credentials, environment variables, network URL, runtime
arguments, or package-manager wrapper.

## Claude Code

Register the official local stdio form at user scope:

```bash
claude mcp add --transport stdio --scope user apodexis -- /absolute/path/to/apodexis/bin/apx-mcp
claude mcp get apodexis
claude mcp list
```

Start a Claude Code session and use `/mcp` for the session view. Client command
syntax may vary by installed version; consult its official documentation and
verify actual server discovery. This guide does not imply that the client is
installed or configured on your machine.

## Codex-compatible clients

Codex CLI can register the local server directly:

```bash
codex mcp add apodexis -- /absolute/path/to/apodexis/bin/apx-mcp
```

The equivalent user configuration is:

```toml
[mcp_servers.apodexis]
command = "/absolute/path/to/apodexis/bin/apx-mcp"
args = []
startup_timeout_sec = 10
tool_timeout_sec = 130
```

Verify discovery, then inspect `/mcp` inside a Codex session:

```bash
codex mcp get apodexis --json
codex mcp list --json
```

This config applies to the local Codex host. ChatGPT web does not read a local
Codex configuration or launch binaries from the user's machine.

## Generic newline-delimited stdio

The following executable transcript speaks MCP `2025-11-25` directly. Each
input object occupies one line:

```bash
/absolute/path/to/apodexis/bin/apx-mcp <<'JSONRPC'
{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-11-25","capabilities":{},"clientInfo":{"name":"apodexis-manual-check","version":"1"}}}
{"jsonrpc":"2.0","method":"notifications/initialized","params":{}}
{"jsonrpc":"2.0","id":2,"method":"tools/list","params":{}}
{"jsonrpc":"2.0","id":3,"method":"resources/list","params":{}}
{"jsonrpc":"2.0","id":4,"method":"resources/read","params":{"uri":"apodexis://spec/language"}}
{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"apodexis_capabilities","arguments":{}}}
JSONRPC
```

The initialized notification has no `id` and receives no response. stdout must
contain JSON-RPC only; logs or wrapper banners on stdout corrupt the protocol.
Correlate responses by JSON-RPC `id`. This native server dispatches calls serially.

## Agent reference

By default read `apodexis://spec/language`, `apodexis://spec/types` and
`apodexis://spec/stdlib`. To reduce context, choose **one** of these alternatives:

- `apodexis://spec/compact` combines syntax, examples and every builtin signature.
- `apodexis://spec/core` covers syntax, types, JSON, traps and two runnable
  examples. Add `apodexis://spec/index` and read relevant topics as needed.

Use `resources/read` for each URI. For example, start a tabular task with
`apodexis://stdlib/csv` and add `apodexis://stdlib/collections` for sorting.
If a task spans families, check both: selecting JSON may also need text
operations from `apodexis://stdlib/text`. See the [comparison](benchmarks.md#agent-documentation).
Use `apodexis://guide/editing`, `apodexis://guide/modules` or
`apodexis://guide/effects` for specialized workflows.

Two read-only `tools/call` examples (params only):

```json
{"name":"apodexis_lookup","arguments":{"name":"decimal_round"}}
```
```json
{"name":"apodexis_find","arguments":{"query":"group records by field","limit":3}}
```

Exact spelling includes operators. Find ranks a close spelling first, then
distinct words in names, aliases, topics and descriptions. Matching name words
in order helps distinguish conversions. Remaining ties retain registry order.
Include both action and operand: `read stdin`, `read file chunk`, `write bytes to
stdout` or `write text to stdout`. Some details and topic pages link to a companion
family (for example, JSON Pointer selection and string prefix tests). These links
do not affect ranking or grant access to an effect.
It is a local English keyword index, not an embedding service. Lookups accept
1–64 UTF-8 bytes; queries 1–256; neither accepts blank text or NUL. The default
limit is 4; set 1–8. An empty `matches` list is an ordinary miss. Each entry
includes a positional signature, detail, optional example text (empty when not
provided) and a topic URI. `apodexis_search` still searches *saved tools*.
Suggestions in diagnostic messages are hints, not edits or executable repairs.

### Check compact syntax in the active client

Call `apodexis_run` with these arguments. This is an execution check, not a
write to the saved-tool library:

```json
{"source":"M projection\nF main xs:[i64]->[i64] = [E x xs ? (> x 0) : (* x 2)]\n","input":[-1,3,0,7],"limits":{"fuel":10000,"max_input_bytes":2048,"max_output_bytes":2048}}
```

Require `status: "ok"` and `output: [6,14]`. `apodexis_lookup` with
`{"name":"trim"}` returns the `str_trim` signature. Short names do not add
opcodes, tools or permissions. Preserve the original source when saving or
editing; canonical output may be longer. See [compact forms](https://apodexis.dev/spec/compact.html).

## Reuse compiled tools in the same session

After initialization/discovery, verify the authored source and execute its useful
source tests. For repeated calls:

1. `apodexis_compile` accepts inline `source` and returns an opaque `artifact_id`.
   It checks tests but does not execute them; it is not a verify/test verdict.
2. `apodexis_invoke` accepts the actual returned ID, JSON `input` and all three
   RunLimits fields. It reuses the immutable image, not previous results; every
   call has fresh worker, memory, fuel and I/O state.
3. `apodexis_release` frees the handle/storage when finished.

Keep one MCP connection/server process alive throughout this sequence. Starting
one executable per call, reconnecting, `/reload-mcp` or releasing the handle ends
its usability; save exact source and compile it again in a new session. Handles
are not executable paths, portable packages or a persistent registry. The default
operator-owned store is 8 artifacts / 64 MiB; models cannot raise storage limits.

See [the exact responses, examples and shutdown rules](compiled-artifacts.md),
[the reusable configuration validator](config-validator.md#reuse-the-validator-through-mcp)
and [the separate measured round trips](../benchmarks/mcp_reuse/README.md).

## Authority and security boundary

Source text and JSON input are inline request values; no API accepts a path.
The resources are fixed shipped data under `resources/`, and request/result shapes are checked against the bundled protocol catalog. The compiler/server has authority to read its own distribution data and launch only QBE, the platform assembler/linker and generated native workers. It exposes no client-selected paths, arbitrary process command, network request, environment access, roots, sampling, prompts, HTTP or host callback. Native computation workers have separate kernel syscall and resource restrictions.

The native server exposes 15 default tools (28 with `--library`), including compile/invoke/release, inline module bundling, checked metadata/pseudocode and source-hash-guarded canonical repairs. Nothing mutates a source file implicitly: repairs return revised inline source only. Query `tools/list` and capabilities to discover the exact supported native interface. Clients must impose a finite timeout; this serial server does not currently interrupt an in-flight worker on an MCP cancellation notification.

## Troubleshooting

- **Server will not start:** confirm the configured path is absolute, ends in
  `bin/apx-mcp`, exists, and is executable. Rebuild the release
  binary if necessary.
- **Protocol parse errors:** launch the binary directly, without a wrapper that
  prints to stdout. Only JSON-RPC may appear there.
- **Calls time out unexpectedly:** preserve timeout layering: the client tool
  timeout must exceed 30 seconds; its finite connect/startup timeout is
  separate.
- **Old or missing tools/resources:** test the server, then restart the client
  or refresh MCP discovery (`/reload-mcp`, `/mcp`, or the client's equivalent).
- **A compiled handle returns `A203`:** use the same live session and an active
  returned handle. Released/foreign/reconnected handles cannot be recovered by
  editing their string; compile the retained source again.
- **A request contains a filename:** read the file in the client and send its
  contents inline. Apodexis intentionally has no file/path authority.

## Official references

- [Hermes MCP documentation](https://hermes-agent.nousresearch.com/docs/user-guide/features/mcp)
- [Claude Code MCP documentation](https://docs.anthropic.com/en/docs/claude-code/mcp)
- [Claude Desktop local MCP help](https://support.anthropic.com/en/articles/10949351-getting-started-with-model-context-protocol-mcp-on-claude-for-desktop)
- [Codex MCP documentation](https://developers.openai.com/codex/mcp)
- [MCP 2025-11-25 specification](https://modelcontextprotocol.io/specification/2025-11-25)
