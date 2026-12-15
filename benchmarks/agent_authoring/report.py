"""Deterministic reporting from verified trial receipts only."""
import argparse
import csv
from pathlib import Path
from statistics import median

from audit import audit, per_success
from costs import verify
from corpus import tasks, wire


LANES={'apx':'Apodexis','py':'Python','js':'JavaScript','prior':'Pre-expansion'}


def med(nums,div=1):
    return round(median(nums)/div,3) if nums else None


def summary(rows):
    success=sum(r['success'] for r in rows)
    locked=sum(r['locked'] for r in rows)
    usage=[r['usage'] for r in rows]
    total=[u['totalTokens'] for u in usage]
    out=[u['outputTokens'] for u in usage]
    samples=[ns for r in rows for ns in r.get('samples',[])]
    return dict(trials=len(rows),first=sum(r['success'] and len(r['attempts'])==1 for r in rows),
                exact=success,locked=locked,false_positive=locked-success,
                first_check_rejects=sum(r['attempts'][0]=='check' for r in rows),
                first_public_failures=sum(r['attempts'][0]=='public' for r in rows),
                repairs=sum(len(r['attempts'])-1 for r in rows),
                repaired_success=sum(len(r['attempts'])>1 and r['success'] for r in rows),
                errors=sum(r['runtime_errors'] for r in rows),wrong_outputs=sum(r['mismatches'] for r in rows),
                replay_drift=sum(r['replay_drift'] for r in rows),
                input_tokens=sum(u['inputTokens'] for u in usage),output_tokens=sum(out),total_tokens=sum(total),
                reasoning_output=sum(u['reasoningOutputTokens'] for u in usage),cached_input=sum(u['cachedInputTokens'] for u in usage),
                total_per_success=per_success(total,success),output_per_success=per_success(out,success),
                median_output=med(out),median_source_bytes=med([r['source_bytes'] for r in rows]),
                median_program_bytes=med([r['program_bytes'] for r in rows]),distinct_submissions=len({r['source_hash'] for r in rows}),
                median_model_s=med([r['model_ns'] for r in rows],1e9),
                median_check_and_score_ms=med([r['adapter_ns'] for r in rows],1e6),
                median_compile_ms=med([r['compile_ns'] for r in rows if r.get('compile_ns')],1e6),
                case_executions=len(samples),median_case_ms=med(samples,1e6),
                median_fuel=med([f for r in rows for f in r.get('fuel',[])]))


def grouped(rows,lanes=LANES):
    return {k:summary([r for r in rows if r['lane']==k]) for k in lanes if any(r['lane']==k for r in rows)}


def aggregate(study,costs=None):
    rows=study['trials'];corpus=tasks()
    study['primary']=grouped(rows,['apx','py','js'])
    study['shared']=grouped([r for r in rows if corpus[r['task']]['previous']],['apx','prior'])
    study['task']={k:grouped([r for r in rows if r['task']==k]) for k in corpus}
    study['mode']={m:grouped([r for r in rows if r['mode']==m],['apx','py','js']) for m in ('new','edit','rewrite')}
    study['failures']=[r['id'] for r in rows if not r['success']]
    study['proposals']=sum(len(r['attempts']) for r in rows)
    study['executions']=sum(len(r.get('samples',[])) for r in rows)
    lanes={r['id']:r['lane'] for r in rows}
    if costs is not None:
        study['cold']={}
        for k in LANES:
            data=[v for v in costs if lanes[v['id']]==k]
            if not data:
                continue
            v={'count':len(data)}
            for key,label,unit in [('ns','ms',1e6),('cpu_us','cpu_ms',1000),('peak_kib','rss_mib',1024)]:
                xs=[item[key] for item in data]
                v[label]=[round(f(xs)/unit,3) for f in (min,median,max)]
            study['cold'][k]=v
    return study


def markdown(s):
    lines=['# Phase 4 · Can Astra author reusable tools?', '',
           f"**{s['model']}** · {s['effort']} effort · {len(s['trials'])} trials, {s['proposals']} source proposals, {s['executions']:,} held-out executions including replays.", '',
           'The primary study covers eight new utilities and four maintenance tasks. Each has three fresh contexts per language. The additional 12 predecessor trials cover only the first four utilities. These are descriptive observations from one hosted route, not 120 different workloads.', '',
           '## Correctness and authoring cost', '',
           '| Language | First pass | Final | Repairs | Passed public, failed hidden | Output tokens / success | Total tokens / success | Median model seconds |',
           '|---|---:|---:|---:|---:|---:|---:|---:|']
    def tab(rows,cols):
        for k,r in rows.items():
            vals=[str(r[c]) if r[c] is not None else '—' for c in cols]
            lines.append('| '+LANES[k]+' | '+' | '.join(vals)+' |')
    for k,v in s['primary'].items():
        n=v['trials']
        lines.append(f"| {LANES[k]} | {v['first']}/{n} | {v['exact']}/{n} | {v['repairs']} | {v['false_positive']} | {v['output_per_success']} | {v['total_per_success']} | {v['median_model_s']} |")
    if all(v['first']==v['trials'] for v in s['primary'].values()):
        lines+=['','**All three passed on the first attempt.** This corpus did not distinguish correctness or test how well a model repairs mistakes. No repair advantage was established.']
    if s['failures']:
        lines+=['','Unsuccessful trial IDs (including any secondary trials): '+', '.join(map(str,s['failures']))+'. See the per-trial ledger.']
    lines+=['','| Language | Input | Of which cached | Output | Of which reasoning | Total | Median submission bytes |',
            '|---|---:|---:|---:|---:|---:|---:|']
    tab(s['primary'],['input_tokens','cached_input','output_tokens','reasoning_output','total_tokens','median_source_bytes'])
    lines+=['','Tokens are the final Codex usage totals for each proposal, including failures. Cached input is a subset, not a subtraction. Preflight is separate. Apodexis received its three complete MCP reference documents on each request; Python and JavaScript relied on prior training and a short allowlist. This measures that workflow, not the intrinsic cost of a language. No billed price is inferred.', '',
            '## Equivalent tasks before and after expansion', '',
            '| Release | Trials | First pass | Final | Repairs | Output / success | Total / success | Median source bytes |',
            '|---|---:|---:|---:|---:|---:|---:|---:|']
    tab(s['shared'],['trials','first','exact','repairs','output_per_success','total_per_success','median_source_bytes'])
    lines+=['','Only queue, labels, ledger and dispatch are matched across 927a861 and 3cdb1c0. The guides changed too. Model outputs are not constrained to a particular algorithm.', '',
            '## Maintaining existing tools', '',
            '| Language | Edit exact | Rewrite exact | Edit output / success | Rewrite output / success | Edit median bytes | Rewrite median bytes |',
            '|---|---:|---:|---:|---:|---:|---:|']
    for k in s['primary']:
        a=s['mode']['edit'][k];b=s['mode']['rewrite'][k]
        lines.append(f"| {LANES[k]} | {a['exact']}/{a['trials']} | {b['exact']}/{b['trials']} | {a['output_per_success']} | {b['output_per_success']} | {a['median_source_bytes']} | {b['median_source_bytes']} |")
    lines+=['','Two requirements, each attempted three times per delivery mode. All languages saw the same starter logic. Apodexis used real library edit, preview, commit and source readback; scripts used replacement within a fixed driver. No claim about large-project maintenance.', '',
            '## Individual tasks', '', 'Cells show exact trials out of three, then median output tokens including any repairs.', '',
            '| Task | Apodexis | Python | JavaScript | Pre-expansion |','|---|---:|---:|---:|---:|']
    for name,records in s['task'].items():
        lines.append('| '+name+' | '+' | '.join(f"{records[k]['exact']}/3 · {records[k]['median_output']}" if k in records else '—' for k in LANES)+' |')
    lines+=['','## Execution boundaries', '',
            '| Workflow | Hidden calls | Median call ms | Median compile ms | Median fuel |',
            '|---|---:|---:|---:|---:|']
    tab(s['primary'],['case_executions','median_case_ms','median_compile_ms','median_fuel'])
    lines+=['','The retained MCP handle invokes a fresh restricted native process. The script runner starts a new sandbox and interpreter per input. These calls include different setup costs. They do **not** establish core computation speed.']
    if 'cold' in s:
        lines+=['','### Separate cold-process check', '',
                'Every correct primary program was rerun once per hidden input after collection. Same outer sandbox, same CPU, prebuilt native executables vs. fresh interpreters. Values are min / median / max. Each result was checked again.', '',
                '| Language | Calls | Wall ms | CPU ms | Peak RSS MiB |','|---|---:|---:|---:|---:|']
        for k in s['primary']:
            if k not in s['cold']:continue
            v=s['cold'][k]
            lines.append(f"| {LANES[k]} | {v['count']} | "+' | '.join(' / '.join(map(str,v[c])) for c in ('ms','cpu_ms','rss_mib'))+' |')
        lines+=['','Includes process startup, runtime loading, input and output. Excludes namespace setup and native compilation. The interpreter loads source; the compiled ELF does not. Peak RSS includes loaded code and libraries. The original supervisor high-water marks were not used as guest memory. These are tiny inputs, not long-running services.']
    lines+=['','## Audit trail','',f"- Frozen collector `{s['harness']}`.",f"- Protocol SHA-256 `{s['protocol']}`.",f"- Completion SHA-256 `{s['seal']}`.",
            f"- Unscored campaign preflight: {s['preflight']['totalTokens']:,} tokens. Collection time: {s['elapsed_s']:,} s.",
            '- Repetitions used fresh, ephemeral contexts. The service chooses sampling and may cache prefixes. Thread identity was checked and reroutes were disallowed; the service does not attest its internal build.',
            '- Public validation locked each submission before hidden scoring. Every hidden case required two exact typed JSON matches. Unknown, interrupted and missing receipts fail the audit.', '']
    return '\n'.join(lines)


def render(d,dest,sha,costdir=None):
    study=audit(d,sha)
    samples=verify(d,costdir,study) if costdir else None
    aggregate(study,samples)
    dest.mkdir(mode=0o700,exist_ok=False)
    (dest/'report.md').write_text(markdown(study))
    (dest/'report.json').write_text(wire(study)+'\n')
    with (dest/'trials.csv').open('w',newline='') as f:
        out=csv.writer(f)
        cols=['id','task','lane','repeat','mode','locked','success','mismatches','runtime_errors','replay_drift',
              'source_bytes','program_bytes','model_ns','adapter_ns','source_hash']
        usage=['inputTokens','cachedInputTokens','outputTokens','reasoningOutputTokens','totalTokens']
        out.writerow(cols+['proposals','repairs']+usage)
        for r in study['trials']:
            out.writerow([r[k] for k in cols]+[len(r['attempts']),len(r['attempts'])-1]+[r['usage'][k] for k in usage])
    print('Verified:',len(study['trials']),'trials;',study['proposals'],'proposals;',study['executions'],'held-out executions')


if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('directory',type=Path);ap.add_argument('dest',type=Path)
    ap.add_argument('--sha256',required=True);ap.add_argument('--costs',type=Path)
    args=ap.parse_args()
    render(args.directory,args.dest,args.sha256,args.costs)
