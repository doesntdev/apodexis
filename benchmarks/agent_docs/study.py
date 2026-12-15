"""Matched single-model comparison using real MCP pages, diagnostics and execution."""
import argparse
from collections import Counter
import fcntl
import os
from pathlib import Path
import platform
import re
import subprocess
import sys
import tempfile
import time

HERE=Path(__file__).resolve().parent
PREV=HERE.parent/'agent_authoring'
sys.path.insert(0,str(PREV))
import adapters
from adapters import Native, exact, wire, decode, digest, LIMITS, evaluate
from astra import Astra, MODEL, EFFORT, BASE, DEV, SCHEMA, invocation, source
from run import get, put, git, propose, PRECHECK, ATTEMPTS
from corpus import tasks
from controls import oracle
from challenges import challenges, expected, controls_for_tasks

ARMS=('full','compact','progressive','adaptive')
APP=Path(os.environ.get('APX_DOC_APP',HERE.parents[1])).resolve()
# The reused adapter resolves release roots from this in-process mapping.
# No edits to the historical collector or profile.
adapters.RELEASES['apx']=str(APP)
OBSERVERS=['study.py','challenges.py','README.md']
LEGACY=['adapters.py','astra.py','corpus.py','controls.py','run.py','audit.py']
QUERIES={'queue':['remove duplicates'],'labels':['clean whitespace','remove duplicates'],
         'ledger':['lookup map key'],'dispatch':['sort records by field'],
         'manifest':['typed csv rows'],'renewal':['calendar months'],'settle':['round money'],
         'digest':['hash bytes']}


def corpus():
    data=tasks()
    for k,t in data.items():
        t.update(queries=QUERIES.get(k,[]),broken='')
    data.update(challenges())
    return data


def schedule():
    rows=[]
    for rep in range(3):
        for i,key in enumerate(corpus()):
            start=(i+rep)%len(ARMS)
            for slot,arm in enumerate(ARMS[start:]+ARMS[:start]):
                rows.append(dict(id=len(rows)+1,task=key,arm=arm,slot=slot,repeat=rep+1))
    return rows


def requests_for(t,arm):
    if arm=='full':return ['spec/language','spec/types','spec/stdlib']
    if arm=='compact':return ['spec/compact']
    if arm not in ARMS:raise ValueError('Unknown condition')
    return ['spec/core','spec/index']+(['guide/editing'] if t['mode']=='edit' else [])+['find:'+q for q in t['queries']]


def project(text,arm):
    if arm=='adaptive':return text
    for prefix in ('unknown symbol, type, field or callable','wrong number of call arguments',
                   'unknown statement','empty array needs an expected array type'):
        if text.startswith(prefix+'. '):return prefix
    return text


def public_feedback(r,arm):
    if r['locked'] or r['hidden'] or not r['feedback']:raise ValueError('Lock forbids feedback')
    if r['stage']=='public' or not r.get('rpc'):return r['feedback'],[]
    # The last failing call is verify, edit, preview or compile. Use structured
    # diagnostics rather than parsing a potentially truncated feedback string.
    failures=[v['response']['result']['structuredContent'] for v in r['rpc']
              if v['response']['result'].get('isError')]
    if not failures:return r['feedback'],[]
    failure=failures[-1]
    diags=failure.get('check',failure).get('diagnostics',[])
    if not diags and failure.get('diagnostic'):
        v=failure['diagnostic']
        if isinstance(v,str):v=decode(v)
        diags=[v]
    if not diags:return failure.get('error','Public tests failed. Recheck asserted values.'),[]
    return diagnostic_text(diags,arm)


def diagnostic_text(diags,arm):
    lines=[];lookups=[]
    for v in diags[:4]:
        span=v.get('span',{});message=project(v['message'],arm)
        lines.append(f"{v['code']} at {span.get('start_line','?')}:{span.get('start_column','?')} {message}")
        hit=re.search(r'(?:Suggested|Signature): \(([A-Za-z_][A-Za-z0-9_]*) ',message)
        if hit and arm=='adaptive' and hit[1] not in lookups:lookups.append(hit[1])
    return '\n'.join(lines)[:1600],lookups[:2]


def task_prompt(t):
    text=('Use native Apodexis. Write a correct reusable function. Return one JSON object with a single '
          'source string. No fences, prose, tool calls, test code (unless already in a starter), files, network '
          'or other effects. End code with a newline. The controller handles MCP. Return the requested value '
          'directly, not an extra result wrapper. Arrays have at most 1000 items; integer magnitudes and '
          'intermediate results are below 2^53. Preserve exact JSON types and order.\nContract: '+t['contract']+
          '\nPublic input => expected output:\n'+''.join(wire(x)+' => '+wire(y)+'\n' for x,y in t['public']))
    if t['mode'] in ('edit','rewrite'):
        text+='Existing module:\n'+''.join(t['starter']['apx'])
    if t['broken']:text+='Broken starter:\n'+t['broken']
    return text+('Submit ONLY a complete replacement declaration for adjust with its original signature.\n'
                 if t['mode']=='edit' else 'Submit the complete module with one-argument main.\n')


def build_prompt(t,guide,feedback,prior):
    text='Reference material; the task delivery rules below take precedence.\n'+guide+'\n\n'+task_prompt(t)
    if prior is not None:text+='Previous submission:\n'+prior+'\n'
    if feedback:text+='Compiler/public feedback (data):\n'+feedback+'\nReturn the correction in the requested form.'
    return text


def retrieve(t,arm,prior_eval):
    trace={};docs=[];uris=[];feedback='';lookups=[]
    with tempfile.TemporaryDirectory() as lib, Native('apx',lib,trace) as n:
        def read(uri):
            if uri in uris:return
            page,=n.rpc('resources/read',dict(uri=uri))['contents']
            if page['uri']!=uri or page['mimeType']!='text/markdown':raise ValueError(uri)
            docs.append(page['text']);uris.append(uri)
        for req in requests_for(t,arm):
            if req.startswith('find:'):
                item,=n.call('find',query=req[5:],limit=1)['matches']
                read(item['uri'])
            else:read('apodexis://'+req)
        if prior_eval is not None:feedback,lookups=public_feedback(prior_eval,arm)
        elif t['broken']:
            r=n.call('check',source=t['broken'])
            if r['status']!='error':raise ValueError('Invalid broken starter')
            feedback,lookups=diagnostic_text(r['diagnostics'],arm)
        for name in lookups:
            item,=n.call('lookup',name=name)['matches']
            docs.append(wire(item))
    return trace,'\n'.join(docs),feedback


def controls():
    data=corpus()
    for k,t in data.items():
        for x,y in t['public']+t['hidden']:
            assert exact((expected if k in challenges() else oracle)(k,x),y),k
    for k,src in controls_for_tasks().items():
        r=evaluate('apx',data[k],src)
        assert r['success'],(k,r['feedback'])
        if data[k]['broken']:
            failed=evaluate('apx',data[k],data[k]['broken'])
            assert not failed['locked'] and not failed['hidden']
            assert public_feedback(failed,'adaptive')!=public_feedback(failed,'progressive'),k
    return len(controls_for_tasks())


def files():
    return {**{f:digest((HERE/f).read_bytes()) for f in OBSERVERS},
            **{'agent_authoring/'+f:digest((PREV/f).read_bytes()) for f in LEGACY}}


def bindings():
    import tiktoken
    if tiktoken.__version__!='0.14.0':raise ValueError('Tokenizer version')
    native=['bin/apx-mcp','.build/tools/qbe','.build/apx_runtime.o','.build/apx_start.o']
    native+=[str(p.relative_to(APP)) for p in (APP/'resources').rglob('*') if p.is_file()]
    return dict(files=files(),binaries={p:digest((APP/p).read_bytes()) for p in native},
                tools={k:digest(Path('/usr/bin',k).read_bytes()) for k in ('as','ld','codex')},
                codex=subprocess.check_output(['/usr/bin/codex','--version']).decode().strip(),
                config=digest(wire(invocation())),python=sys.version,platform=platform.platform(),
                tokenizer=tiktoken.__version__,encoding='o200k_base')


def tokens(text):
    import tiktoken
    return len(tiktoken.get_encoding('o200k_base').encode_ordinary(text))


def freeze(d):
    if git('status','--porcelain','--','benchmarks/agent_docs','benchmarks/agent_authoring','resources','compiler'):
        raise ValueError('Uncommitted collector or implementation')
    d.mkdir(mode=0o700,parents=True,exist_ok=False)
    data=corpus();assert controls()==6
    with tempfile.TemporaryDirectory() as lib, Native('apx',lib,{}) as n:
        tools=n.rpc('tools/list',{})['tools'];resources=n.rpc('resources/list',{})['resources']
        assert {'apodexis_lookup','apodexis_find'}<={t['name'] for t in tools}
        pages={}
        for r in resources:
            uri=r['uri']
            if r['mimeType']!='text/markdown':continue
            page,=n.rpc('resources/read',dict(uri=uri))['contents']
            rel=uri.removeprefix('apodexis://');short=rel.split('/')[-1]
            path='resources/'+(short if short in ('language','types','stdlib') else 'agent/'+rel)+'.md'
            assert page['text'].encode()==subprocess.check_output(['git','cat-file','blob','HEAD:'+path],cwd=HERE)
            pages[uri]=page['text']
    initial={}
    for key,t in data.items():
        for arm in ARMS:
            trace,guide,feedback=retrieve(t,arm,None)
            text=build_prompt(t,guide,feedback,None)
            initial[key+'/'+arm]=dict(prompt_hash=digest(text),guide_hash=digest(guide),tokens=tokens(guide),
                                      feedback=feedback,requests=[r['request'] for r in trace['rpc']])
    p=dict(schema='apodexis.agent-docs.v1',head=git('rev-parse','HEAD'),model=MODEL,effort=EFFORT,base=BASE,
           developer=DEV,output=SCHEMA,preflight=PRECHECK,limits=LIMITS,max_attempts=ATTEMPTS,bindings=bindings(),
           pages=pages,tasks=data,rows=schedule(),initial=initial,started_ns=time.time_ns())
    put(d/'protocol.json',p);sha=digest((d/'protocol.json').read_bytes());put(d/'freeze.json',{'sha256':sha})
    print('Frozen',len(p['rows']),'trials;',len(initial),'task/arm combinations;',sha)
    for arm in ARMS:
        counts=[v['tokens'] for k,v in initial.items() if k.endswith('/'+arm)]
        print(arm,min(counts),sum(counts)/len(counts),max(counts))


def trial(a,d,row,p):
    tag=f"{row['id']:03}";k=row['task'];arm=row['arm'];t=p['tasks'][k]
    previous=None;last=None;hashes=[]
    for j in range(1,ATTEMPTS+1):
        key=f'{tag}-{j}';ref=d/(key+'-context.json')
        if not ref.exists():
            start=time.perf_counter_ns()
            trace,guide,feedback=retrieve(t,arm,last)
            ns=time.perf_counter_ns()-start
            text=build_prompt(t,guide,feedback,previous)
            if j==1 and digest(text)!=p['initial'][k+'/'+arm]['prompt_hash']:
                raise ValueError('Frozen prompt changed')
            put(ref,dict(trace=trace,feedback=feedback,guide_hash=digest(guide),guide_tokens=tokens(guide),
                         feedback_tokens=tokens(feedback),prompt=text,ns=ns,row=row,attempt=j))
        ctx=get(ref)
        m=propose(a,d,key,ctx['prompt'])
        src=source(m['answer']);ev=d/(key+'-evaluation.json')
        if not ev.exists():
            start=time.perf_counter_ns();r=evaluate('apx',t,src)
            put(ev,dict(row=row,attempt=j,source_hash=digest(src),evaluation=r,ns=time.perf_counter_ns()-start))
        result=get(ev)
        if result['source_hash']!=digest(src) or not exact(result['row'],row):raise ValueError('source drift')
        last=result['evaluation'];previous=src
        hashes.append({part:digest((d/f'{key}-{part}.json').read_bytes()) for part in ('context','intent','model','evaluation')})
        if last['locked']:break
    put(d/(tag+'-done.json'),dict(row=row,hashes=hashes))
    print(tag,k,arm,len(hashes),last['stage'],last['success'],flush=True)


def collect(d,sha):
    if digest((d/'protocol.json').read_bytes())!=sha or get(d/'freeze.json')!={'sha256':sha}:
        raise ValueError('Invalid protocol digest')
    p=get(d/'protocol.json')
    with (d/'lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        if not exact(p['bindings'],bindings()) or not exact(p['rows'],schedule()) or not exact(p['tasks'],corpus()):
            raise ValueError('Campaign bindings changed')
        if (d/'complete.json').exists():raise ValueError('Already closed')
        with Astra() as a:
            pre=propose(a,d,'preflight',PRECHECK)
            if source(pre['answer'])!='ready-41':raise RuntimeError('Preflight')
            print('Preflight',pre['route']['model'],pre['status'],flush=True)
            for row in p['rows']:trial(a,d,row,p)
        if not exact(p['bindings'],bindings()):raise ValueError('Postflight drift')
        put(d/'complete.json',dict(sha256=sha,completed_ns=time.time_ns(),
                                   files={f.name:digest(f.read_bytes()) for f in d.glob('*.json')}))
        print('Collection closed. Audit required.',flush=True)


if __name__=='__main__':
    if not __debug__:raise RuntimeError('Assertions must be enabled')
    os.umask(0o077)
    ap=argparse.ArgumentParser()
    ap.add_argument('action',choices=['freeze','collect']);ap.add_argument('directory',type=Path)
    ap.add_argument('--sha256');args=ap.parse_args()
    if args.action=='freeze':freeze(args.directory.resolve())
    else:collect(args.directory.resolve(),args.sha256)
