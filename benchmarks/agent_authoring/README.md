# Single-model reusable-tool authoring study

This optional benchmark measures **the workflow**, not just the syntax of a language. A fresh ephemeral Codex thread submits a structured source artifact; the controller supplies reference material, operator-owned validation and any public diagnostics. No interactive shell or model-selected tool loop. This is not the historic row-diff experiment. No model calls run from Make or from the tests.

## Prespecified comparisons

Use only GPT-6.3 Astra (`gpt-6.3-astra`, medium effort) on a ChatGPT-authenticated Codex app server, OpenAI provider, no provider model fallback. Pin the model catalog and thread response, fail on a reroute, and require a completed correlated turn, unchanged input and usage totals. The service controls sampling, output limits, hidden model build and caching. The app-server reports the resolved thread model, not a signed backend-build identity. No local inference or automated judge. Every proposal is a fresh thread. One serial controller, three rotations, no favorable resampling. The repetitions are not seeded or guaranteed statistically independent.

The 12 tasks are eight new utilities (queue deduplication, label cleanup, signed ledger, stable dispatch, CSV, renewal date, cent rounding, Base64 digest) and two maintenance requirements (cap and tiered fees) each as a helper replacement and a whole-program rewrite. The latter use the same starter and expected outputs within each pair. This means ten distinct behaviors, not twelve unrelated workloads. Three repetitions in each of Apodexis, Python and JavaScript: 108 primary trials. Add 12 runs using pre-expansion Apodexis only on the first four compatible tasks. Do not compare its overall rate to the other lanes across all tasks. Primary language positions rotate evenly; the predecessor rotates through insertion slots. Do not generalize from these tasks to other models or other work.

## Public checks and scoring

All fixtures are synthetic. Each contract has two visible cases. The supplied reference is the complete three-document language/types/stdlib set from the corresponding server, plus rounding-mode clarification for the expanded library. These are not the full website or a worked solution. Scripts rely on pretrained knowledge and a library allowlist. Documentation volume and differing prior familiarity are real asymmetries. Only public checks can trigger another proposal. The first public pass locks source. Up to three source proposals total; the fresh repair prompt includes only the task, previous proposal and its public feedback. No holdout result, name or input is returned. The controller never strips prose, guesses a patch or fixes code. Private expectations are checked independently in `controls.py` before scoring.

Success requires **every** hidden result to match twice, with exact JSON types and array order, no unexpected fields and object key order irrelevant. Failure to lock is a failed trial. A public pass with a hidden error is a false positive, never a repair opportunity. Count first-pass exactness, final exactness, proposal errors and repair outcomes separately. Report model output, input, cached input (subset), total tokens including failures per exact success (undefined at zero), source bytes and authoring latency. No invented price or joint ranking. A correctness tie is not an authoring win. An unresolved provider or runner failure is an incomplete study. A successful process exit alone is not a verdict.

## Execution cost and isolation

The script runtimes are Python 3.14 and Node 26 under Linux Bubblewrap, no network or project/home mount, a fresh process per case, 2 CPU seconds, 5 seconds wall, 1.5 GiB address space, 64 KiB accepted output, 1 MiB hard file bound. Only synchronous JSON main functions. Guard checks supplement OS isolation; they are not the sandbox. A Python declaration or JS helper fragment is inserted in an unchanged driver. Apodexis uses native MCP verify, stable reformatting, compile, retained handle invocation with 1,000,000 fuel and 64 KiB I/O, then release. Edits use actual save → replace → preview → commit → inspect in a disposable library. No host grants. No user's tools touched. The runner's public examples replace a model-written self-test requirement in *all* languages.

For locked programs retain per-call elapsed nanoseconds to complete response bytes. Apodexis includes RPC and a fresh restricted worker, excludes compilation; scripts include namespace setup, interpreter startup, source load and JSON transport. Record native compile separately. `wait4` measurements describe the process waited on (MCP session or sandbox supervisor), **not** isolated guest CPU/RSS. Compare workflows, not instruction speed. No cold/warm inference claims. No external test data or secret inputs. Treat generated source and logs as untrusted data.

## Reproduction

Use the exact two installed native releases in `$APX_RELEASES/{927a861,3cdb1c0}` (default `~/.local/share/apodexis/`), Linux x86-64 with `/usr/bin/{codex,python3,node,bwrap,prlimit,as,ld}`. This protocol uses the Codex 0.177.4 [app-server](https://developers.openai.com/codex/app-server/) stdio schema, an existing supported ChatGPT login, read-only sessions with empty environments, no other configured model provider and no user hooks. Only `collect` requests model inference; it consumes subscription quota. Run in a finite supervised job under your own account. Do not expose private raw receipts in a public repository.

```sh
B=benchmarks/agent_authoring
/usr/bin/python3 -B -m unittest discover -s "$B/tests" -v
/usr/bin/python3 -B "$B/controls.py"
/usr/bin/python3 -B "$B/run.py" freeze .local/authoring-run
# Only with authorization, substituting the new digest printed above:
/usr/bin/python3 -B "$B/run.py" collect .local/authoring-run --sha256 "$DIGEST"
```

Freeze writes the exact source/toolchain hashes, schedule, task cases and prompts before scoring. Keep the same program versions for recovery. `collect` checks those bindings and its expected SHA, records intent before submission and results before verification, and refuses unresolved intents. It can resume a settled prefix without repeating scored calls. No automatic retries or restart policy. Archive the receipts and matching harness for offline audit. Test/qualification calls and preflight are not scored. No published claims or automated service changes are implied.
