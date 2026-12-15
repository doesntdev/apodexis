"""Opt-in Astra comparison, using the original isolated adapters and locked trials."""
import argparse
from collections import Counter
import fcntl
import os
from pathlib import Path
from statistics import mean, median
import sys
import tempfile
import time
import tiktoken

HERE = Path(__file__).resolve().parent
HARNESS = HERE.parent / 'agent_authoring'
sys.path.insert(0, str(HARNESS))
from corpus import tasks, exact, wire
from adapters import RELEASES, Native, evaluate, digest, app, LIMITS
from astra import Astra, MODEL, EFFORT, BASE, DEV, SCHEMA
from audit import model_record, verify_eval, require
from controls import oracle
from run import put, get, git, prompt as original, trial, propose, repair, PRECHECK, ATTEMPTS, bindings

# Set the shared resolver only inside this standalone process; no existing
# release directory, protocol or archived evaluation is changed.
RELEASES.update(prior='baseline', apx='candidate')
LANES = ('prior','apx','py')
STUDY = 'apodexis.compact.authoring.v1'
BREVITY = ('Minimize generated source tokens without sacrificing correctness. '
           'Prefer compact forms in your language, clear short names and no comments.\n')
FILES = ('campaign.py','README.md','test_protocol.py','../agent_authoring/audit.py','../../tools/token_profile.py')
PINS = {'prior':'1ceb0bbe48278096d861e415221d10636cda688d671f62d21f9d41fc35b977ca',
        'apx':'bdb2a7ab1e827875bb2fc14b73578fd3934b1fbc2531d2ebc083bdf7d7ed561d'}
ENC = tiktoken.get_encoding('o200k_base')


def schedule():
    rows=[]
    for rep in range(3):
        for i,name in enumerate(tasks()):
            shift=(i+rep)%3
            for slot,lane in enumerate(LANES[shift:]+LANES[:shift]):
                rows.append(dict(id=len(rows)+1,repeat=rep+1,task=name,lane=lane,slot=slot))
    return rows


def prompt(t,lane,guides):
    # Same task, starter, rounding guidance and brevity request for both releases.
    if lane in RELEASES:
        return BREVITY + original(t,'apx',{'apx':guides[lane]})
    return BREVITY + original(t,lane,guides)


def targets(a,b,p):
    valid = min(r['exact'] for r in (a,b,p)) > 0
    return dict(source=valid and a['source']*b['exact']*10 <= b['source']*a['exact']*7,
                output=valid and a['output']*p['exact']*5 <= p['output']*a['exact']*4,
                quality=valid and a['first']>=b['first'] and a['exact']>=b['exact'])


def frozen_files():
    return {k:digest((HERE/k).read_bytes()) for k in FILES}


def inputs():
    b=bindings()
    b['study_files']=frozen_files()
    require(tiktoken.__version__=='0.14.0','pin tiktoken 0.14.0')
    for lane in RELEASES:
        binary=b['binaries'][lane]
        require(binary['bin/apx-mcp']==PINS[lane], 'unexpected build: '+lane)
        binary['guide']=digest((app(lane)/'resources/agent/spec/compact.md').read_bytes())
    return b


def fixture_check():
    for name,t in tasks().items():
        for x,y in t['public']+t['hidden']:
            require(exact(oracle(name,x),y),'incorrect fixture: '+name)


def freeze(d):
    require(not git('status','--porcelain','--','benchmarks/token_efficiency','benchmarks/agent_authoring','tools/token_profile.py'), 'uncommitted harness')
    fixture_check()
    bound=inputs()
    guides={};refs={}
    for lane in RELEASES:
        refs[lane]={}
        with tempfile.TemporaryDirectory() as lib, Native(lane,lib,refs[lane]) as client:
            uri='apodexis://spec/compact'
            require(uri in {r['uri'] for r in client.rpc('resources/list',{})['resources']}, 'missing guide')
            doc,=client.rpc('resources/read',{'uri':uri})['contents']
            require(doc['uri']==uri and digest(doc['text'])==bound['binaries'][lane]['guide'], 'guide bytes')
            guides[lane]=doc['text']
    p=dict(schema=STUDY, harness=git('rev-parse','HEAD'), model=MODEL, effort=EFFORT,
           developer=DEV, base=BASE, response=SCHEMA, preflight=PRECHECK, attempt_cap=ATTEMPTS,
           limits=LIMITS,bindings=bound, references=refs, guides=guides,tasks=tasks(),rows=schedule(),
           affinity=sorted(os.sched_getaffinity(0)),started_ns=time.time_ns(),tokenizer=[ENC.name,tiktoken.__version__],
           prompts={k+'/'+lane:prompt(t,lane,guides) for k,t in tasks().items() for lane in LANES})
    d.mkdir(mode=0o700,parents=True,exist_ok=False)
    put(d/'protocol.json',p)
    sha=digest((d/'protocol.json').read_bytes())
    put(d/'freeze.json',dict(protocol=sha))
    print('Frozen',len(p['rows']),'trials;',len(p['prompts']),'prompts;',sha)


def validate(d,sha):
    require(__debug__ and digest((d/'protocol.json').read_bytes())==sha==get(d/'freeze.json')['protocol'],'protocol hash')
    p=get(d/'protocol.json')
    for key,value in dict(schema=STUDY,model=MODEL,effort=EFFORT,base=BASE,developer=DEV,response=SCHEMA,
                          preflight=PRECHECK,attempt_cap=ATTEMPTS,limits=LIMITS,tasks=tasks(),rows=schedule(),
                          tokenizer=[ENC.name,tiktoken.__version__]).items():
        require(exact(p[key],value),'protocol drift: '+key)
    require(p['bindings']['study_files']==frozen_files(),'study files changed')
    for k,sha_file in p['bindings']['files'].items():
        require(digest((HARNESS/k).read_bytes())==sha_file,'adapter drift')
    for lane in RELEASES:
        request=p['references'][lane]['rpc'][-1]
        doc,=request['response']['result']['contents']
        meta=p['bindings']['binaries'][lane]
        require(meta['bin/apx-mcp']==PINS[lane] and request['request']['params']['uri']==doc['uri']=='apodexis://spec/compact'
                and doc['text']==p['guides'][lane] and digest(doc['text'])==meta['guide'],'reference mismatch')
    require(p['prompts']=={k+'/'+lane:prompt(t,lane,p['guides']) for k,t in tasks().items() for lane in LANES},'prompt set')
    return p


def collect(d,sha):
    with (d/'lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        p=validate(d,sha)
        require(not (d/'complete.json').exists() and exact(inputs(),p['bindings']), 'sealed or changed inputs')
        require(sorted(os.sched_getaffinity(0))==p['affinity'],'affinity')
        with Astra() as a:
            m=propose(a,d,'preflight',PRECHECK)
            answer,_=model_record(get(d/'preflight-intent.json'),m,PRECHECK,set())
            require(answer=='ready-41','preflight')
            print('Preflight passed',MODEL,flush=True)
            for row in p['rows']:
                trial(a,d,row,p)
        require(exact(inputs(),p['bindings']),'postflight drift')
        put(d/'complete.json',dict(protocol=sha,completed_ns=time.time_ns(),
                                   files={f.name:digest(f.read_bytes()) for f in d.glob('*.json')}))
        print('Sealed. Offline review required.')


def audit(d,sha):
    p=validate(d,sha)
    fixture_check()
    seal=get(d/'complete.json')
    inventory={f.name:digest(f.read_bytes()) for f in d.glob('*.json') if f.name!='complete.json'}
    require(seal['protocol']==sha and inventory==seal['files'],'receipt seal')
    seen=set(); required={'protocol.json','freeze.json','preflight-model.json','preflight-intent.json'}
    pre=get(d/'preflight-model.json')
    answer,_=model_record(get(d/'preflight-intent.json'),pre,PRECHECK,seen)
    require(answer=='ready-41','preflight')
    last=pre['start_ns']; results=[]
    for row in schedule():
        ident=f"{row['id']:03}"
        filename=ident+'-done.json'; required.add(filename)
        done=get(d/filename); attempts=done['hashes']
        require(exact(row,done['row']) and 1<=len(attempts)<=ATTEMPTS,'schedule')
        k,lane=row['task'],row['lane'];t=tasks()[k]
        base=text=p['prompts'][k+'/'+lane]
        stats=Counter()
        for j,hashes in enumerate(attempts,1):
            require(set(hashes)=={'intent','model','evaluation'},'missing data')
            record={}
            for part,hash_ in hashes.items():
                filename=f'{ident}-{j}-{part}.json';required.add(filename)
                require(inventory[filename]==hash_,'receipt hash')
                record[part]=get(d/filename)
            m=record['model'];ev=record['evaluation'];v=ev['evaluation']
            require(m['start_ns']>last and m['user_agent']==pre['user_agent'],'order/client')
            last=m['start_ns']
            src,u=model_record(record['intent'],m,text,seen)
            require(exact(row,ev['row']) and exact(ev['attempt'],j) and ev['source']==src and ev['source_hash']==digest(src)
                    and ev['source_bytes']==len(src.encode()) and ev['observed_ns']>0,'authored text')
            verdict=verify_eval(lane,t,src,v,p['bindings']['binaries'].get(lane))
            require(v['stage']==verdict['stage'],'stage')
            stats.update(source=len(ENC.encode_ordinary(src)),wire=len(ENC.encode_ordinary(m['answer'])),
                         output=u['outputTokens'],reasoning=u['reasoningOutputTokens'],input=u['inputTokens'],
                         cached=u['cachedInputTokens'],total=u['totalTokens'],model_ns=m['ns'],adapter_ns=ev['observed_ns'],
                         hidden=len(v['hidden']),drift=verdict['replay_drift'],calls=len(v.get('rpc',[])))
            if j<len(attempts):text=repair(base,src,v)
        require(verdict['locked'] or j==ATTEMPTS,'early stop')
        results.append(dict(**row,**stats,first=int(j==1 and verdict['success']),exact=int(verdict['success']),
                            false_pass=int(verdict['locked'] and not verdict['success']),retries=j-1))
    require(required==set(inventory) and seal['completed_ns']>last>p['started_ns'],'coverage/time')
    totals={}
    for lane in LANES:
        rows=[r for r in results if r['lane']==lane]
        sums={k:sum(r[k] for r in rows) for k in [*stats,'first','exact','false_pass','retries']}
        totals[lane]=dict(**sums,trials=len(rows),guide=len(ENC.encode_ordinary(p['guides'].get(lane,''))),
                          median_model_s=median(r['model_ns'] for r in rows)/1e9,
                          mean_model_s=mean(r['model_ns'] for r in rows)/1e9)
    return dict(protocol=sha,harness=p['harness'],seal=digest((d/'complete.json').read_bytes()),
                targets=targets(totals['apx'],totals['prior'],totals['py']),totals=totals,trials=results)


if __name__=='__main__':
    os.umask(0o077)
    parser=argparse.ArgumentParser()
    parser.add_argument('action',choices=('freeze','collect','audit'))
    parser.add_argument('directory',type=Path)
    parser.add_argument('--sha256')
    args=parser.parse_args(); directory=args.directory.resolve()
    if args.action=='freeze':freeze(directory)
    elif args.action=='collect':collect(directory,args.sha256)
    else:print(wire(audit(directory,args.sha256)))
