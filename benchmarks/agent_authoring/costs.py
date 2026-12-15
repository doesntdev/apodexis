"""Supplementary post-authoring cold process measurements. Never calls Codex."""
import argparse
import os
from pathlib import Path
import platform
import subprocess as sp
import tempfile
import time

from adapters import BWRAP, PY_RUN, JS_RUN, app, digest, limits, guard, RELEASES, LIMITS, reap, deadline
from audit import require, audit, positive
from corpus import wire, decode, exact, tasks
from run import HERE, get, put


def build_launcher(tmp):
    exe=tmp/'meter'
    sp.run(['/usr/bin/cc','-std=c99','-O2','-Wall','-Wextra','-Werror',str(HERE/'meter.c'),
            '-o',str(exe)],check=True,timeout=20)
    return exe


def compile_native(tmp,i,lane,r):
    src=tmp/f'{i}.apx';exe=tmp/f'prog-{i}'
    src.write_text(r['program'])
    sp.run(limits(True)+[str(app(lane)/'bin/apodexis'),'build',str(src),'-o',str(exe)],
           stdout=sp.DEVNULL,check=True,timeout=15,env={'PATH':'/usr/bin'})
    ref,=[q['response']['result']['structuredContent'] for q in r['rpc']
          if q['request']['params'].get('name')=='apodexis_compile']
    require(digest(exe.read_bytes())==ref['program_sha256'],'retained ELF mismatch')
    return exe


def measure(meter,lane,program,x,native):
    cmd=limits(lane in RELEASES)+BWRAP+['--ro-bind',str(meter),'/meter']
    if lane in RELEASES:
        args=['/program','--fuel',str(LIMITS['fuel']),'--max-input-bytes','65536','--max-output-bytes','65536']
        cmd+=['--ro-bind',str(native),'/program']
        payload=wire(x)
    elif lane in ('py','js'):
        require(not guard(lane,program),'refused script')
        args=(['/usr/bin/python3','-ISB','-c',PY_RUN] if lane=='py' else
              ['/usr/bin/node','--permission','--max-old-space-size=96','-e',JS_RUN])
        payload=wire(dict(src=program,input=x))
    elif lane=='floor':
        args=['/usr/bin/true'];payload=''
    else:
        raise ValueError('unknown lane')
    with tempfile.TemporaryFile() as inp, tempfile.TemporaryFile() as out, tempfile.TemporaryFile() as err:
        inp.write(payload.encode());inp.seek(0)
        p=sp.Popen(cmd+['--','/meter']+args,stdout=out,stderr=err,stdin=inp,env={},start_new_session=True)
        try:
            with deadline(6):
                reap(p)
        except TimeoutError:
            reap(p,True)
            raise
        out.seek(0);err.seek(0)
        stdout=out.read(65537).decode();stderr=err.read(2048).decode(errors='replace')
        require(p.returncode==0 and len(stdout.encode())<65537,'child failed: '+stderr[:250])
        record=decode(stderr)
    if lane!='floor':
        response=decode(stdout)
        if lane in RELEASES:
            require(response['status']=='ok','native run failed')
            response=response['output']
        record.update(stdout=stdout,output=response)
    return record


def validate_sample(s,i,index,want,lane):
    require(exact([s['id'],s['index'],s['exit']],[i,index,0]),'order/status')
    require(all(positive(s[k]) for k in ('cpu_us','peak_kib','ns')),'invalid resource counter')
    observed=decode(s['stdout'])
    if lane in RELEASES:
        require(observed['status']=='ok','failed native worker')
        observed=observed['output']
    require(exact(observed,s['output']) and exact(observed,want),'resource replay output mismatch')


def manifest():
    return {name:digest((HERE/name).read_bytes()) for name in ('meter.c','costs.py','RESOURCES.md')}


def scores(d,rows):
    for row in rows:
        if row['success']:
            i=row['id'];last=len(row['attempts'])
            r=get(d/f'{i:03}-{last}-evaluation.json')['evaluation']
            yield i,row,r


def host(cpu):
    gov=Path(f'/sys/devices/system/cpu/cpu{cpu}/cpufreq/scaling_governor')
    return dict(cpu=cpu,affinity=sorted(os.sched_getaffinity(0)),governor=gov.read_text().strip() if gov.exists() else None,
                load=os.getloadavg(),platform=platform.platform(),time_ns=time.time_ns())


def collect(d,dest,report):
    orig=os.sched_getaffinity(0);cpu=max(orig)
    slots=list(scores(d,report['trials']))
    dest.mkdir(mode=0o700,exist_ok=False)
    with tempfile.TemporaryDirectory() as tmp:
        root=Path(tmp);exe=build_launcher(root)
        native={i:compile_native(root,i,row['lane'],r) for i,row,r in slots if row['lane'] in RELEASES}
        os.sched_setaffinity(0,{cpu})
        try:
            inputs=tasks()
            settings=dict(protocol=report['protocol'],seal=report['seal'],source=manifest(),launcher=digest(exe.read_bytes()),
                          before=host(cpu),floor=measure(exe,'floor','',None,None),schedule=[i for i,_,_ in slots],
                          native={str(k):digest(f.read_bytes()) for k,f in native.items()})
            put(dest/'protocol.json',settings)
            samples=0
            with (dest/'samples.jsonl').open('x') as file:
                for i,row,r in slots:
                    for j,(x,y) in enumerate(inputs[row['task']]['hidden']):
                        v=measure(exe,row['lane'],r['program'],x,native.get(i))
                        v.update(id=i,index=j)
                        file.write(wire(v)+'\n');file.flush()
                        validate_sample(v,i,j,y,row['lane']);samples+=1
                os.fsync(file.fileno())
            put(dest/'complete.json',dict(after=host(cpu),samples=samples,
                hashes={k:digest((dest/k).read_bytes()) for k in ('protocol.json','samples.jsonl')}))
        finally:
            os.sched_setaffinity(0,orig)


def verify(d,dest,report):
    meta=get(dest/'protocol.json');seal=get(dest/'complete.json')
    require(exact(meta['source'],manifest()) and meta['protocol']==report['protocol'] and meta['seal']==report['seal'],'resource input binding')
    require(exact(seal['hashes'],{k:digest((dest/k).read_bytes()) for k in ('protocol.json','samples.jsonl')}),'resource hashes')
    require(all(exact(meta['before'][k],seal['after'][k]) for k in ('cpu','affinity','governor','platform')),'host drift')
    values=[decode(line) for line in (dest/'samples.jsonl').read_bytes().splitlines()]
    slots=list(scores(d,report['trials']))
    require(exact(meta['schedule'],[i for i,_,_ in slots]),'resource schedule')
    at=0;corpus=tasks()
    for i,row,r in slots:
        if row['lane'] in RELEASES:
            comp,=[q['response']['result']['structuredContent'] for q in r['rpc']
                   if q['request']['params'].get('name')=='apodexis_compile']
            require(meta['native'][str(i)]==comp['program_sha256'],'ELF provenance')
        for j,(_,want) in enumerate(corpus[row['task']]['hidden']):
            v=values[at];at+=1
            validate_sample(v,i,j,want,row['lane'])
            if row['lane'] in RELEASES:
                res=decode(v['stdout'])
                require(res['source_hash']==comp['source_hash'] and exact(res['fuel_used'],r['hidden'][j]['fuel']),'native replay identity')
    require(exact(at,seal['samples']) and at==len(values),'unexpected sample count')
    return values


if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('action',choices=['measure','verify'])
    ap.add_argument('directory',type=Path);ap.add_argument('dest',type=Path)
    ap.add_argument('--sha256',required=True)
    args=ap.parse_args()
    os.umask(0o077)
    report=audit(args.directory,args.sha256)
    if args.action=='measure':
        collect(args.directory,args.dest,report)
    values=verify(args.directory,args.dest,report)
    print('Verified cold child resources and full outputs:',len(values))
