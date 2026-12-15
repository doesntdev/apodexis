# Token efficiency: matched Astra authoring protocol

This is a new opt-in experiment, not a revision of earlier cohorts. It uses the pinned Phase 4 contracts, literal public/hidden fixtures, independent oracle, transport, model controls, sandbox and receipt validators in `../agent_authoring/`. No request runs in `make`, in tests, during freeze or during offline audit. Keep logs and responses private. No model-selected retrieval or tools. Do not run untrusted source on the host.

## Frozen comparison

12 contracts (eight utilities, two maintenance behaviors each as replacement and rewrite) × three conditions × three serial rotations. Each task visits each lane position once. `prior` and `apx` receive respectively the baseline and candidate compiler's actual compact MCP guide, plus identical brevity instructions, task, starter and public inputs. `py` uses Python 3.14, its existing import allowlist and the same brevity instruction and contracts. These are authored workflows, **not an isolated syntax effect**. The model's prior knowledge, guide changes and ordinary sampling variation matter. No promises of repeatable seeds, provider internals, cache hits or prices.

Baseline source tree `66241056d708d2353f825830e54a5643b376de87` and candidate `2e3dd2e18c354a89cf597983d8c353baa54d85a4`. Use the standard Linux x86-64 builds. Compiler SHA-256 pins are in campaign.py. Each release's QBE, runtime, launcher and reference hashes are frozen before scoring. Set `APX_RELEASES` to a private parent containing `baseline/` and `candidate/` extracted kits. No production tool library. The controller verifies Codex on the ChatGPT account route with GPT-6.3 Astra, medium effort, isolated fresh threads, no model fallback, system access or additional models. The service controls sampling. Never retry an intent without a settled result. The preflight and controls are excluded from scores.

Use at most three proposals. Each public failure may trigger one repair using only public feedback. The first public pass locks the source. Require exact JSON types, field sets and array order on every hidden fixture, twice, without replay drift. Apodexis uses real verification, formatting, per-session compilation and isolated invocation (1,000,000 fuel and 65,536-byte I/O bounds, no grants); for replacement use the actual MCP edit workflow. Python runs inside the same bounded Bubblewrap harness as Phase 4. No hidden feedback. Any infrastructure failure, missing receipt or changed binding disqualifies the claim until resolved.

Primary targets, tested without rounding:

1. At least **30% less generated source** per exact success than baseline, measured by tiktoken 0.14.0 `o200k_base` on each submitted UTF-8 string.
2. At least **20% fewer provider output tokens** per exact success than Python, including reasoning as reported. This is not the source tokenizer.
3. No decrease in first-pass or final exact successes versus baseline. Zero successes means no win. Count failed proposals and failed trials in costs. Report totals, cache, retries, mean and median model times, JSON transmission size and exact counts. Contract weights are the same; one helper replacement is a fragment rather than a complete file. No post-hoc filtering, no code rewriting. Do not combine historical scores with the new trials.

## Commands

Use a private, new run path and an isolated Python with the above tokenizer and cached encoding. The `collect` command alone uses the authorized subscription. Record the printed hash before submitting. Run with a bounded supervisor. Audit in a separate output directory, never inside RUN.

```sh
python -B benchmarks/token_efficiency/test_protocol.py
python -B benchmarks/token_efficiency/campaign.py freeze RUN
python -B benchmarks/token_efficiency/campaign.py collect RUN --sha256 DIGEST
python -B benchmarks/token_efficiency/campaign.py audit RUN --sha256 DIGEST > report.json
```

For an offline source profile, run `python -B tools/token_profile.py --json examples/*.apx`. Each file has its own token stream. The first byte of each token determines its source line, including tokens spanning newlines. The JSON column counts the compact `{"source":...}` envelope, not a provider invoice.
