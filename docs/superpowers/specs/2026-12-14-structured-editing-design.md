# Structured editing of saved Apodexis programs

An agent should be able to read and replace a single named declaration, add a regression test and review the effects without regenerating the entire tool. Support six library-only authoring MCP operations: `apodexis_symbols`, `apodexis_read_symbol`, `apodexis_edit`, `apodexis_impact`, `apodexis_preview`, `apodexis_commit_edit`. Leave plain authoring, approved serving, and compiler repairs separate.

## Approach

Use checked compiler identities and exact UTF-8 spans. Raw search/replace would corrupt same-spelled strings, comments or field names; canonicalizing the whole AST would drop non-executable text. Keep original source outside the changed declarations and bound edits to top-level functions, types and tests. List and read by pinned name/version. Report direct dependencies, transitive callers, affected tests, entrypoint reachability and checked contract differences. Resolve a batch against its original source; replacement fragments use final names. Reject injected extra declarations, duplicate targets and dangling references.

Keep bounded, immutable drafts in session memory, keyed by base and candidate identity. Staging and preview never publish. Preview executes existing host-denied verification and reports the diff, contract change and test results. Revalidate the exact candidate on commit, require a successful preview, guard the head under the existing publication lock, and preserve the existing durable mutation-ID receipts. A retry after restart must return the original success even without the draft. Earlier versions remain callable. No new privileges, dependencies, schema migrations, background jobs or weakening of runtime limits.

## Delivery

Verify native source and package, then use the extracted native server with an isolated, private operator directory in the active Hermes profile. No other profiles, remote publishing, host capabilities, model calls, or global client patches. Verify a real client save, a targeted edit and rollback across sessions. Keep example programs and expected outputs non-sensitive.
