# Change a saved tool

Preserve authored syntax, not `fmt` output. Projections, folds, guarded bindings
and expression functions expand into ordinary statements. For a replacement,
send a complete declaration such as `F double n:i64->i64 = (* n 2)`.

Requires the operator's `--library` server. Discover first: `apodexis_search` finds saved tools; `apodexis_find` searches language builtins. Pin `name` and `version`. Use `apodexis_symbols`, then `apodexis_read_symbol` and `apodexis_impact` with the exact `symbol`. Impact means reachable, not necessarily changed behavior.

1. `apodexis_edit` with `name`, `expected_version` and `changes`. Each change has `op` and `symbol`. `replace` or `add`: include `source`, one complete declaration. `rename`: include `new_name`. `remove`: no other field. Up to 32 distinct targets. Preserve `main` and the interface unless explicitly changing it.
2. `apodexis_preview` with `name`, `expected_version`, `edit_id`. Review the contract, diff and passing tests. A draft is not a saved version.
3. Only when authorized, `apodexis_commit_edit` with those fields and a unique `mutation_id`. Stay in one session. Compare saved `tool.source_text_hash` to the preview `candidate_hash`. Inspect and invoke the new pinned version (`apodexis_invoke_saved` with input and limits).

On conflict re-read the head; do not overwrite. After an uncertain commit retry identical arguments and mutation ID. A lost unpublished draft needs restaging. Rollback appends a version. Compiler-issued `apodexis_apply_repairs` is separate: unchanged repair objects, matching `expected_source_text_hash` and explicit `allow_suggestive`, then verify. Diagnostic suggestions are not repair IDs.
