"""Read-only scorer for the Phase 4B receipts. Does not call a model or run candidates."""
import argparse
from collections import Counter, deque
import csv
from pathlib import Path
from statistics import mean, median

import study as s
from audit import verify_eval, require, positive, model_record
from corpus import exact, decode, wire
from adapters import digest
from run import get


def decode_trace(t,arm,prior,trace,pages):
    queue=deque(trace['rpc'])
    seq=0;counts=Counter();docs=[];seen=set()

    def rpc(method,params):
        nonlocal seq
        seq+=1
        require(queue,'missing context receipt')
        row=queue.popleft();q=row['request'];reply=row['response']
        require(exact(q,dict(id=seq,method=method,jsonrpc='2.0',params=params)),'retrieval identity')
        require(exact(reply['id'],seq) and reply['jsonrpc']=='2.0' and 'error' not in reply and positive(row['ns']), 'retrieval correlation')
        return reply['result']

    def read(uri):
        if uri in seen:return
        require(uri in pages,'undiscovered topic')
        page,=rpc('resources/read',dict(uri=uri))['contents']
        require(exact(page,dict(uri=uri,text=pages[uri],mimeType='text/markdown')),'wrong document')
        docs.append(page['text']);counts['read']+=1;seen.add(uri)

    def tool(method,**args):
        raw=rpc('tools/call',dict(name='apodexis_'+method,arguments=args))
        val=raw['structuredContent'];counts[method]+=1
        require(exact(decode(raw['content'][0]['text']),val) and raw['isError'] is (method=='check'),'tool content')
        if method=='check':
            require(val['status']=='error' and val['source_text_hash']=='apxs1:'+digest(t['broken']),'starter rejection')
            return val['diagnostics']
        require(val['schema']=='apodexis.reference.v1' and val['status']=='ok' and len(val['matches'])==1,'retrieval count')
        hit=val['matches'][0]
        require(hit['uri'].startswith('apodexis://stdlib/') and hit['uri'] in pages and
                hit['signature'].startswith(('('+hit['name']+' ', '('+hit['name']+')')) and
                any(line.partition('  ; ')[0]==hit['signature'] for line in pages[hit['uri']].splitlines())
                and hit['detail'],'wrong match')
        return hit

    hello=rpc('initialize',{})
    require(hello['serverInfo']['name']=='apodexis-qbe' and hello['protocolVersion']=='2025-11-25',
            'wrong reference server')
    for q in s.requests_for(t,arm):
        if q.startswith('find:'):read(tool('find',query=q[5:],limit=1)['uri'])
        else:read('apodexis://'+q)
    feedback='';lookups=[]
    if prior is not None:feedback,lookups=s.public_feedback(prior,arm)
    elif t['broken']:feedback,lookups=s.diagnostic_text(tool('check',source=t['broken']),arm)
    for name in lookups:
        hit=tool('lookup',name=name)
        require(hit['name']==name,'wrong exact lookup')
        docs.append(wire(hit))
    require(not queue,'extra context access')
    return '\n'.join(docs),feedback,counts


def accept(rows,arm):
    full=[r for r in rows if r['arm']=='full'];alt=[r for r in rows if r['arm']==arm]
    if len(full)!=54 or len(alt)!=54 or sum(r['guide'] for r in alt)*10>sum(r['guide'] for r in full)*3:
        return False
    for subset in (s.tasks(),s.challenges(),s.corpus()):
        for outcome in ('first','success'):
            if sum(r[outcome] for r in alt if r['task'] in subset)<sum(r[outcome] for r in full if r['task'] in subset):
                return False
    for key in s.corpus():
        if all(r['success'] for r in full if r['task']==key) and not all(r['success'] for r in alt if r['task']==key):
            return False
    return True


def trial(d,p,row,seen,agent,previous):
    tag=f"{row['id']:03}";name=row['task'];arm=row['arm'];t=p['tasks'][name]
    done=get(d/(tag+'-done.json'));hashes=done['hashes']
    require(exact(row,done['row']) and 1<=len(hashes)<=s.ATTEMPTS,'trial identity')
    prev_src=None;prior=None;attempts=[];files={tag+'-done.json'}
    for i,refs in enumerate(hashes,1):
        require(set(refs)=={'context','intent','model','evaluation'},'attempt file list')
        data={}
        for k,v in refs.items():
            f=d/f'{tag}-{i}-{k}.json';files.add(f.name)
            require(digest(f.read_bytes())==v,'altered evidence '+f.name)
            data[k]=get(f)
        c=data['context'];m=data['model'];ev=data['evaluation']
        for rec in (c,ev):
            require(exact(rec['row'],row) and exact(rec['attempt'],i) and positive(rec['ns']),'attempt identity')
        guide,fb,calls=decode_trace(t,arm,prior,c['trace'],p['pages'])
        if i==1:
            initial=p['initial'][name+'/'+arm]
            require(exact(initial,dict(prompt_hash=digest(c['prompt']),guide_hash=digest(guide),tokens=s.tokens(guide),
                                       feedback=fb,requests=[j['request'] for j in c['trace']['rpc']])), 'frozen prompt drift')
        require(c['guide_hash']==digest(guide) and exact(c['guide_tokens'],s.tokens(guide)) and c['feedback']==fb
                and exact(c['feedback_tokens'],s.tokens(fb)),'guidance accounting')
        text=s.build_prompt(t,guide,fb,prev_src)
        require(c['prompt']==text and m['user_agent']==agent and m['start_ns']>previous,'prompt/agent/chronology')
        previous=m['start_ns']
        src,usage=model_record(data['intent'],m,text,seen)
        require(ev['source_hash']==digest(src),'program binding')
        r=ev['evaluation'];verdict=verify_eval('apx',t,src,r,p['bindings']['binaries'])
        require(verdict['stage']==r['stage'],'validation phase')
        if i<len(hashes):require(not verdict['locked'],'resubmission after lock')
        prev_src=src;prior=r
        attempts.append(dict(status=verdict['stage'],guide=c['guide_tokens'],feedback=c['feedback_tokens'],
                             calls=dict(calls),usage=usage,model_ns=m['ns'],context_ns=c['ns'],check_ns=ev['ns'],
                             source_bytes=len(src.encode()),sha256=digest(src)))
    require(prior is not None and (prior['locked'] or len(attempts)==s.ATTEMPTS),'early exit')
    counts=Counter();units=Counter()
    for a in attempts:
        counts.update(a['calls']);units.update(a['usage'])
    result=dict(**row,tries=len(attempts),first=len(attempts)==1 and verdict['success'],
                success=verdict['success'],locked=verdict['locked'],hidden_runs=len(prior['hidden']),
                wrong_outputs=verdict['mismatches'],runtime_errors=verdict['runtime_errors'],drift=verdict['replay_drift'],
                reads=counts['read'],find=counts['find'],lookup=counts['lookup'],starter_checks=counts['check'],
                guide=sum(a['guide'] for a in attempts),feedback=sum(a['feedback'] for a in attempts),
                input=units['inputTokens'],output=units['outputTokens'],cached=units['cachedInputTokens'],
                total=units['totalTokens'],model_ms=sum(a['model_ns'] for a in attempts)/1e6,
                retrieval_ms=sum(a['context_ns'] for a in attempts)/1e6,validation_ms=sum(a['check_ns'] for a in attempts)/1e6,
                attempts=attempts)
    return result,files,previous


def verify(d,sha):
    import tiktoken
    p=get(d/'protocol.json');seal=get(d/'complete.json')
    require(sha==seal['sha256']==digest((d/'protocol.json').read_bytes())==get(d/'freeze.json')['sha256'],'protocol hash')
    require(p['schema']=='apodexis.agent-docs.v1' and exact(p['bindings']['files'],s.files()),'collector binding')
    require(p['bindings']['tokenizer']==tiktoken.__version__ and p['bindings']['encoding']=='o200k_base','tokenizer')
    require(exact(p['rows'],s.schedule()) and exact(p['tasks'],s.corpus()) and len(p['initial'])==72,'schedule and cases')
    require(exact([p[k] for k in ('model','effort','base','developer','output','limits','max_attempts','preflight')],
                  [s.MODEL,s.EFFORT,s.BASE,s.DEV,s.SCHEMA,s.LIMITS,s.ATTEMPTS,s.PRECHECK]),'model settings')
    require(len(p['pages'])==20,'documents')
    for uri,ref in p['pages'].items():
        part=uri.removeprefix('apodexis://');last=part.split('/')[-1]
        path='resources/'+(last if last in ('language','types','stdlib') else 'agent/'+part)+'.md'
        require(digest(ref)==p['bindings']['binaries'][path],'reference content')
    for key,t in p['tasks'].items():
        for x,y in t['public']+t['hidden']:
            require(exact((s.expected if key in s.challenges() else s.oracle)(key,x),y),'fixture oracle')
    actual={f.name:digest(f.read_bytes()) for f in d.glob('*.json') if f.name!='complete.json'}
    require(exact(actual,seal['files']) and not list(d.glob('*.part')),'completion manifest')
    wanted={'protocol.json','freeze.json','preflight-intent.json','preflight-model.json'}
    seen=set();pre=get(d/'preflight-model.json');previous=pre['start_ns']
    answer,usage=model_record(get(d/'preflight-intent.json'),pre,s.PRECHECK,seen)
    require(answer=='ready-41' and previous>p['started_ns'],'preflight')
    rows=[]
    for row in p['rows']:
        obs,files,previous=trial(d,p,row,seen,pre['user_agent'],previous)
        rows.append(obs);wanted.update(files)
    require(set(actual)==wanted and seal['completed_ns']>previous,'inventory or chronology')
    return dict(protocol=sha,completion=digest((d/'complete.json').read_bytes()),head=p['head'],model=p['model'],
                effort=p['effort'],preflight=usage,elapsed_s=round((seal['completed_ns']-pre['start_ns'])/1e9,2),rows=rows)


def summarize(rs):
    n=len(rs);success=sum(r['success'] for r in rs)
    def avg(k):return round(mean(r[k] for r in rs),2)
    def med(k):return round(median(r[k] for r in rs),3)
    return dict(n=n,first=sum(r['first'] for r in rs),exact=success,locked=sum(r['locked'] for r in rs),
                retries=sum(r['tries']-1 for r in rs),rescued=sum(r['success'] and r['tries']>1 for r in rs),
                public_only=sum(r['locked'] and not r['success'] for r in rs),
                rejected=sum(a['status']=='check' for r in rs for a in r['attempts']),
                public_failure=sum(a['status']=='public' for r in rs for a in r['attempts']),
                guide_avg=avg('guide'),feedback_avg=avg('feedback'),input_avg=avg('input'),output_avg=avg('output'),
                total_avg=avg('total'),per_success=round(sum(r['total'] for r in rs)/success,2) if success else None,
                model_ms=med('model_ms'),retrieval_ms=med('retrieval_ms'),validation_ms=med('validation_ms'),
                combined_ms=round(median(r['model_ms']+r['retrieval_ms']+r['validation_ms'] for r in rs),3),
                **{key:sum(r[key] for r in rs) for key in ('guide','input','output','total','cached','hidden_runs',
                    'drift','wrong_outputs','runtime_errors','reads','find','lookup','starter_checks')})


def aggregate(data):
    rows=data['rows']
    groups={'overall':s.corpus(),'original':s.tasks(),'challenge':s.challenges(),
            'broken':[k for k,t in s.corpus().items() if t['broken']]}
    for k in s.corpus():groups[k]=[k]
    data['groups']={g:{arm:summarize([r for r in rows if r['task'] in keys and r['arm']==arm])
                        for arm in s.ARMS} for g,keys in groups.items()}
    data['gate']={arm:accept(rows,arm) for arm in s.ARMS[1:]}
    stat=data['groups']['overall']
    data['reduction_pct']={arm:{k:round(100*(1-v[k]/stat['full'][k]),2) for k in ('guide','input','total')} for arm,v in stat.items()}
    return data


def markdown(data):
    rows=data['rows'];groups=data['groups'];summary=groups['overall']
    lines=['# Apodexis · agent documentation study','',
           f"{data['model']} · {data['effort']} effort · {len(rows)} trials · {sum(r['tries'] for r in rows)} source proposals · {sum(r['hidden_runs'] for r in rows):,} held-out executions including replays.", '',
           'Each condition used the same compiler and 18 task contracts in three fresh contexts: 12 earlier tasks and six new challenges. Four challenges started with broken source. Each accepted program had to pass both public examples and every hidden input twice. No hidden feedback was returned.', '',
           '## Main result', '',
           '| Guidance | First pass | Final | Retries | Guide tokens / task | Guide reduction | Input tokens / task | Total reduction | Gate |',
           '|---|---:|---:|---:|---:|---:|---:|---:|---|']
    for arm,row in summary.items():
        reduction=data['reduction_pct'][arm]
        verdict='baseline' if arm=='full' else 'pass' if data['gate'][arm] else 'not met'
        lines.append(f"| {arm} | {row['first']}/{row['n']} | {row['exact']}/{row['n']} | {row['retries']} | {row['guide_avg']:,.1f} | {reduction['guide']:.1f}% | {row['input_avg']:,.1f} | {reduction['total']:.1f}% | {verdict} |")
    lines+=['','The gate requires ≥70% fewer guide tokens, no lower first-pass or final count overall or in either subset, and no lost perfect task. A tie is not superiority. Documentation tokens use o200k_base, a proxy, not a service-attested Astra tokenizer. Total reduction uses actual Codex input plus output, including failed proposals. Cached inputs are a subset. No price is inferred.','',
            '## Quality and workflow', '',
            '| Guidance | Original exact | Challenge exact | Broken starters fixed | Check rejects | Public failures | Public-only passes | Rescued |',
            '|---|---:|---:|---:|---:|---:|---:|---:|']
    for arm,r in summary.items():
        scores=' | '.join(str(groups[g][arm]['exact'])+'/'+str(groups[g][arm]['n']) for g in ('original','challenge','broken'))
        lines.append(f"| {arm} | {scores} | {r['rejected']} | {r['public_failure']} | {r['public_only']} | {r['rescued']} |")
    lines+=['','A supplied defect is not a failed proposal. Retries count extra submissions after public rejection, not the first fix of a broken starter. A public-only pass means the locked submission then failed hidden scoring.','',
            '| Guidance | Resource reads | Find | Lookup | Starter checks | Median retrieval ms | Median model ms | Median validation ms | Median combined ms |',
            '|---|---:|---:|---:|---:|---:|---:|---:|---:|']
    for arm,r in summary.items():
        lines.append('| '+arm+' | '+' | '.join(str(r[k]) for k in ('reads','find','lookup','starter_checks','retrieval_ms','model_ms','validation_ms','combined_ms'))+' |')
    lines+=['','The controller routed fixed public topic terms through the actual MCP search and read the matching pages. It did not measure autonomous topic selection. Adaptive adds contextual compiler hints and exact lookups where applicable. Retrieval includes a fresh server, not initial discovery by an interactive user. Combined time sums measured retrieval, model turn and validation per trial; it excludes thread setup and journaling. Service load and cache reuse vary.','',
            '## Observed token usage','', '| Guidance | Input | Cached | Output | Total | Total / success | Avg. feedback tokens |',
            '|---|---:|---:|---:|---:|---:|---:|']
    for arm,r in summary.items():
        lines.append('| '+arm+' | '+' | '.join(str(r[k]) for k in ('input','cached','output','total','per_success','feedback_avg'))+' |')
    lines+=['','## Per-task exact successes out of three','', '| Task | Full | Compact | Progressive | Adaptive |','|---|---:|---:|---:|---:|']
    for k in s.corpus():lines.append('| '+k+' | '+' | '.join(str(groups[k][a]['exact']) for a in s.ARMS)+' |')
    issues=[r for r in rows if not r['first']]
    lines+=['','## Exceptions','']
    if not issues:lines+=['No first-proposal failures. These tasks do not establish a comparative retry advantage.']
    for r in issues:
        lines.append(f"- Trial {r['id']} · {r['arm']} · {r['task']}: {', '.join(a['status'] for a in r['attempts'])}; final exact: {r['success']}; wrong hidden outputs: {r['wrong_outputs']}; runtime errors: {r['runtime_errors']}.")
    lines+=['','## Provenance','',f"- Collector `{data['head']}`. Protocol SHA-256 `{data['protocol']}`.",f"- Completion SHA-256 `{data['completion']}`.",
            f"- Unscored preflight: {data['preflight']['totalTokens']:,} tokens. Elapsed collection: {data['elapsed_s']} s.",
            '- Authenticated Codex route, model fallback disabled. No backend-build attestation or seed guarantee. No other model or automated judge. Earlier measurements are not pooled into this comparison.','']
    return '\n'.join(lines)


if __name__=='__main__':
    if not __debug__:raise RuntimeError('Assertions must be enabled')
    parser=argparse.ArgumentParser()
    parser.add_argument('run',type=Path);parser.add_argument('out',type=Path);parser.add_argument('--sha256',required=True)
    a=parser.parse_args();data=aggregate(verify(a.run,a.sha256));a.out.mkdir(mode=0o700,exist_ok=False)
    (a.out/'report.json').write_text(wire(data)+'\n')
    (a.out/'report.md').write_text(markdown(data))
    with (a.out/'trials.csv').open('w',newline='') as f:
        cols=[k for k in data['rows'][0] if k!='attempts']
        out=csv.DictWriter(f,fieldnames=cols,extrasaction='ignore');out.writeheader();out.writerows(data['rows'])
    print('Verified',len(data['rows']),'trials:',data['gate'],data['reduction_pct'])
