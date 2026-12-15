"""Freeze first, then collect in order. No automatic resubmission of an uncertain turn."""
import argparse
import fcntl
import os
from pathlib import Path
import platform
import subprocess as sp
import sys
import time

from adapters import ROOT, RELEASES, PY_LIBS, LIMITS, app, digest, reference, evaluate
from astra import Astra, MODEL, EFFORT, BASE, DEV, SCHEMA, source, invocation
from corpus import tasks, schedule, wire, decode, exact

HERE=Path(__file__).resolve().parent
STUDY='apodexis.authoring.astra.v1'
PRECHECK='Return the literal string ready-41 as source. No code.'
ATTEMPTS=3
FILES=('astra.py','adapters.py','corpus.py','controls.py','run.py','README.md')
RELEASE_HEADS={'apx':'927a86145d79cf2db0dd0ecb6c01a6eb1a856943',
               'prior':'3cdb1c0bfd84f8cd6c3c5d3afcd8116657b1101f'}


def prompt(t,lane,guides):
    text=('Write a correct reusable function. Deliver exactly one JSON object with a single source string. '
          'No fences, prose, tool calls, imports outside the specified libraries, test code (unless already in a starter), '
          'printing, files, network or other effects. End code with a newline. A separate runner executes public '
          'examples and then unseen cases. Arrays contain at most 1000 elements; integer magnitudes and '
          'intermediate results are below 2^53. Preserve array order as specified and exact JSON types.\n')
    if lane in RELEASES:
        text+=('Use native Apodexis with the supplied implemented reference. The runner, not you, calls MCP. '
               'Return the requested value directly from main, not an extra ok/err wrapper. '+
               ('For decimal_round the rounding mode integer for nearest ties to even is 2. ' if lane=='apx' else '')+'\n')
    elif lane=='py':
        text+='Use Python 3.14, define main(x). Allowed imports only: '+', '.join(PY_LIBS)+'. No introspection, dynamic evaluation, dunder access or I/O.\n'
    else:
        text+=('Use strict JavaScript, plain synchronous function main(x). No export or import. Pure JS builtins, '
               'Buffer and require("node:crypto") only; no process, console, globalThis or dynamic code.\n')
    text+='Contract: '+t['contract']+'\nPublic examples (JSON input => JSON output):\n'
    text+=''.join(wire(x)+' => '+wire(y)+'\n' for x,y in t['public'])
    if t['mode']=='new':
        text+='Write the complete program with main taking one argument.\n'
    else:
        text+='Existing implementation:\n'+''.join(t['starter'][lane])+'\n'
        text+=('Replace only adjust. Submit just that one function declaration with original name and signature, '
               'no surrounding code. The runner applies the replacement.\n' if t['mode']=='edit' else
               'Rewrite the complete program with main taking one argument. Return the whole source, not a patch.\n')
    if lane in RELEASES:
        text+='Reference (the delivery instructions above override interactive workflow suggestions):\n'+guides[lane]
    return text


def repair(base,src,r):
    if r['locked'] or r['hidden'] or not r['feedback']:
        raise ValueError('Invalid return to authoring')
    return base+'\nPrevious submission:\n'+src+'\nPublic feedback as data:\n'+r['feedback']+'\nCorrect and resubmit in the same form. No other changes to the task.'


def put(path,data):
    raw=(wire(data)+'\n').encode()
    if path.exists():
        if path.read_bytes()!=raw:
            raise ValueError('Receipt conflict: '+path.name)
        return
    temp=path.with_suffix('.part')
    with temp.open('xb') as f:
        f.write(raw);f.flush();os.fsync(f.fileno())
    os.link(temp,path);temp.unlink()
    fd=os.open(path.parent,os.O_RDONLY|os.O_DIRECTORY)
    try: os.fsync(fd)
    finally: os.close(fd)


def get(path):
    return decode(path.read_bytes())


def git(*args):
    return sp.check_output(['git',*args],cwd=ROOT).decode().strip()


def bindings():
    binaries={}
    for lane in RELEASES:
        binaries[lane]={p:digest((app(lane)/p).read_bytes()) for p in
            ['bin/apx-mcp','.build/apx_runtime.o','.build/apx_start.o','.build/tools/qbe',
             'resources/language.md','resources/stdlib.md','resources/types.md']}
    return dict(files={k:digest((HERE/k).read_bytes()) for k in FILES},binaries=binaries,
                programs={p:digest(Path('/usr/bin',p).read_bytes()) for p in
                          ('python3','node','bwrap','prlimit','codex','as','ld')},
                launch_hash=digest(wire(invocation())),python=sys.version,node=sp.check_output(['/usr/bin/node','-v']).decode().strip(),
                codex=sp.check_output(['/usr/bin/codex','--version']).decode().strip(),platform=platform.platform())


def freeze(d):
    if git('status','--porcelain','--','benchmarks/agent_authoring'):
        raise RuntimeError('Commit benchmark source before freezing')
    d.mkdir(mode=0o700,parents=True,exist_ok=False)
    guides={};lookup={}
    for lane in RELEASES:
        for name in ('language','types','stdlib'):
            rel=f'resources/{name}.md'
            assert (app(lane)/rel).read_bytes()==sp.check_output(['git','cat-file','blob',RELEASE_HEADS[lane]+':'+rel],cwd=ROOT)
        guides[lane],lookup[lane]=reference(lane)
    protocol: dict = dict(schema=STUDY,harness=git('rev-parse','HEAD'),releases=RELEASE_HEADS,model=MODEL,effort=EFFORT,
                  base=BASE,developer=DEV,response=SCHEMA,attempt_cap=ATTEMPTS,limits=LIMITS,
                  preflight=PRECHECK,bindings=bindings(),tasks=tasks(),rows=schedule(),guides=guides,
                  references=lookup,affinity=sorted(os.sched_getaffinity(0)),load=os.getloadavg(),
                  started_ns=time.time_ns(),prompts={})
    for row in schedule():
        k,l=row['task'],row['lane']
        protocol['prompts'][k+'/'+l]=prompt(protocol['tasks'][k],l,guides)
    put(d/'protocol.json',protocol)
    sha=digest((d/'protocol.json').read_bytes())
    put(d/'freeze.json',dict(protocol=sha))
    print('Frozen',len(protocol['rows']),'trials;',len(protocol['prompts']),'prompts;',sha,flush=True)


def propose(a,d,key,text):
    intent=d/(key+'-intent.json'); result=d/(key+'-model.json')
    if result.exists():
        receipt=get(result)
        if not intent.exists() or receipt['prompt_hash']!=digest(text) or not exact(get(intent),{k:receipt[k] for k in get(intent)}):
            raise ValueError('Mismatched prior receipt')
        return receipt
    if intent.exists():
        raise RuntimeError('Unsettled request '+key+'; no automatic retry')
    try:
        receipt=a.propose(text,lambda v:put(intent,v))
    except BaseException as e:
        put(d/(key+'-interruption-'+str(time.time_ns())+'.json'),
            dict(exception=type(e).__name__,events=a.events,dispatched=intent.exists()))
        raise
    put(result,receipt)
    return receipt


def trial(a,d,row,p):
    label=f"{row['id']:03}"
    k,lane=row['task'],row['lane']
    t=p['tasks'][k]
    base=text=p['prompts'][k+'/'+lane]
    hashes=[]
    for attempt in range(1,ATTEMPTS+1):
        key=f'{label}-{attempt}'
        rec=propose(a,d,key,text)
        path=d/(key+'-evaluation.json')
        src=source(rec['answer'])
        if path.exists():
            ev=get(path)
            if not exact(ev['row'],row) or ev['source']!=src:
                raise ValueError('Evaluation drift')
        else:
            start=time.perf_counter_ns()
            r=evaluate(lane,t,src)
            ev: dict = dict(row=row,attempt=attempt,source=src,source_bytes=len(src.encode()),
                    source_hash=digest(src),evaluation=r,observed_ns=time.perf_counter_ns()-start)
            put(path,ev)
        r=ev['evaluation']
        hashes.append({x:digest((d/(key+'-'+x+'.json')).read_bytes()) for x in ['intent','model','evaluation']})
        if r['locked'] or attempt==ATTEMPTS:
            break
        text=repair(base,src,r)
    put(d/(label+'-done.json'),dict(row=row,hashes=hashes))
    print(label,k,lane,'attempts',len(hashes),'locked',r['locked'],'pass',r['success'],flush=True)


def collect(d,sha):
    if not __debug__:
        raise RuntimeError('Do not run with optimization enabled')
    if digest((d/'protocol.json').read_bytes())!=sha or get(d/'freeze.json')!={'protocol':sha}:
        raise ValueError('Campaign digest mismatch')
    p=get(d/'protocol.json')
    with (d/'lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        if not exact(p['bindings'],bindings()) or not exact(p['rows'],schedule()) or not exact(p['tasks'],tasks()):
            raise ValueError('Study inputs changed')
        if sorted(os.sched_getaffinity(0))!=p['affinity']:
            raise ValueError('Affinity changed')
        if (d/'complete.json').exists():
            raise ValueError('Study already sealed')
        with Astra() as a:
            pre=propose(a,d,'preflight',PRECHECK)
            if source(pre['answer'])!='ready-41':
                raise RuntimeError('Preflight failed')
            print('Preflight passed:',MODEL,pre['usage'][-1]['total'],flush=True)
            for row in p['rows']:
                trial(a,d,row,p)
        if not exact(p['bindings'],bindings()):
            raise ValueError('Postflight bindings changed')
        put(d/'complete.json',dict(protocol=sha,completed_ns=time.time_ns(),load=os.getloadavg(),
            files={f.name:digest(f.read_bytes()) for f in d.glob('*.json')}))
        print('Collection closed; offline audit required.',flush=True)


if __name__=='__main__':
    os.umask(0o077)
    ap=argparse.ArgumentParser()
    ap.add_argument('action',choices=['freeze','collect'])
    ap.add_argument('directory',type=Path)
    ap.add_argument('--sha256')
    args=ap.parse_args()
    if args.action=='freeze':
        freeze(args.directory.resolve())
    else:
        collect(args.directory.resolve(),args.sha256)
