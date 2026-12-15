# Offline audit and resource replay

Keep the exact run directory and its `protocol.json` SHA-256, including every intent, model, evaluation, trial and completion record. Do not modify its files. The primary protocol checks the original six collector files, not the later report generator. Tests execute known fixtures only; audits never regenerate answers or run candidate code.

```sh
B=benchmarks/agent_authoring
# Read-only audit/reaggregation; reports are written to a separate folder.
/usr/bin/python3 -B "$B/report.py" run01 report --sha256 "$DIGEST"
# Optional, separate process-resource pass. Executes only the local owner's
# reviewed, verified source under the same isolation; never run untrusted receipts.
/usr/bin/python3 -B "$B/costs.py" measure run01 costs --sha256 "$DIGEST"
/usr/bin/python3 -B "$B/report.py" run01 full-report --sha256 "$DIGEST" --costs costs
```

The first and last commands require only the matching benchmark scripts and receipts with Python 3.11+; no accounts, installation or compiler are required. Invoke with normal assertions enabled, not `-O`. Run again into another new output directory to compare exact summaries. `report.json` includes per-trial metrics and per-task tables. `trials.csv` is a flattened index of all trials. See [resource protocol](RESOURCES.md) for the separate timing boundaries. The reaggregator checks supplied file digests, trial and method order, all proposals, public transitions, exact observed data, timing samples and replay rather than trusting precomputed score flags. Hashes protect against accidental drift, not a party that controls all evidence and can replace the external trust anchor.
