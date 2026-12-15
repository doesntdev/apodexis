# Documentation

Start with the [project README](../README.md) for setup and a runnable program.
For authoring, read the [searchable guide](https://apodexis.dev/spec/) or the
[language specification entry point](specification.md). To update the website,
see the [site build instructions](../tools/site/README.md).

## Current guides

| Guide | Purpose |
| --- | --- |
| [Compact syntax](https://apodexis.dev/spec/compact.html) | Compare the playground examples with their checked native expansions. |
| [Token efficiency](benchmarks.md#compact-native-authoring--2026-12-15-utc) | Source, JSON and provider measurements; [offline profiler](../tools/token_profile.py). |
| [Specification](specification.md) | Reading order and implemented language/tooling boundaries. |
| [Native backend](qbe-native-backend.md) | C/QBE architecture, compiler C API, build requirements and execution limits. |
| [Native applications](stdlib/native-applications.md) | Build a CLI with arguments, binary streams and exit codes. See the [file copy example](../examples/filecopy.apx). |
| [Standard library](stdlib/README.md) | Typed records, files, CSV, dates, decimals, bytes, archives, and [stream lifetimes](stdlib/stream.md#iteration-lifetimes). |
| [MCP client setup](mcp-client-setup.md) | Local stdio configuration, discovery, timeouts and troubleshooting. |
| [Compiled tools](compiled-artifacts.md) | Session-scoped compile/invoke/release, sealed storage, strict responses and operator limits. |
| [Persistent tool library](tool-library.md) | Save, inspect, invoke and roll back named versions across sessions. |
| [Structured editing](structured-editing.md) | Inspect callers and preview, test and commit a declaration change. |
| [Reviewed tool serving](tool-serving.md) | Expose approved programs with operator-defined permissions and limits. |
| [Configuration validator](config-validator.md) | Typed document validation and repeated MCP invocation. |
| [HTTP client](http-client.md) | Typed native HTTP/HTTPS, strict v2 grants, optional TLS and effect uncertainty. |
| [Host capabilities](capabilities.md) | Operator grants and a two-module file-report walkthrough. |
| [Binary distribution](binary-distribution.md) | Relocatable installed toolchain requirements and use. |
| [Local benchmarks](benchmarks.md) | Streaming memory, agent authoring, reference size, MCP reuse and historical runtime comparisons. |

## Implemented references

- [Language](../resources/language.md): grammar, statements, expressions, modules
  and the agent authoring loop.
- [Types and JSON ABI](../resources/types.md): values, inference and exact
  input/output rules.
- [Standard library](../resources/stdlib.md): pure builtins, host-operation
  signatures, traps and limits.
- [Protocol catalog](../resources/schemas/mcp-agent-catalog.v1.json): MCP tool
  request/result schemas and discovery data.

The first three references are also available as the MCP resources
`apodexis://spec/language`, `apodexis://spec/types` and `apodexis://spec/stdlib`.
For a shorter alternative, use the [compact reference](../resources/agent/spec/compact.md)
or the [core guide](../resources/agent/spec/core.md) and [topic index](../resources/agent/spec/index.md).
Discover the actual server's tools and capabilities before authoring.

## Project guides

- [Contributing](../CONTRIBUTING.md): source setup, tests and compatibility rules.
- [Security policy](../SECURITY.md): trust boundaries and sensitive issue reporting.
- [Changelog](../CHANGELOG.md): public release changes.
- [MIT License](../LICENSE) and [third-party notices](../THIRD_PARTY_NOTICES.md).
