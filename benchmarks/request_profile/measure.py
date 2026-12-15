"""Profile a local, trusted native request fixture without changing a release build."""
import argparse,hashlib,json,os,re,statistics,subprocess as sp,tempfile
from pathlib import Path

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
BUILD=ROOT/'.build'
APX=ROOT/'bin/apodexis'
MODES=['control','counts','timed']

def sha(data): return hashlib.sha256(data).hexdigest()

def marked(il,names,selected):
    out=[];active=False;seen=[]
    for line in il.splitlines():
        m=re.match(r'^function [lw] \$f(\d+)\(',line)
        if m:
            index=int(m[1]);seen.append(index)
            active=not selected or names[index] in selected
        if active and line.strip().startswith('ret '):out.append('    call $meter_leave()')
        out.append(line)
        if active and line=='@start':out.append(f'    call $meter_enter(w {index})')
        if line=='}': active=False
    assert seen==list(range(len(names))) and set(selected)<=set(names)
    return '\n'.join(out)+'\n'

def replace(text,old,new):
    assert text.count(old)==1,old
    return text.replace(old,new)

def build(folder,il,mode):
    # The generated runtime lives only in this private temporary directory.
    runtime=(ROOT/'runtime/apx_runtime.c').read_text()
    runtime=replace(runtime,'static void *allocate(size_t size) {','static void *allocate(size_t size) {\n    meter_alloc(size,0);')
    runtime=replace(runtime,'chunk = calloc(1, header + capacity);','meter_alloc(0,header+capacity); chunk = calloc(1, header + capacity);')
    runtime=replace(runtime,'ALLOW_SYSCALL(__NR_close),','ALLOW_SYSCALL(__NR_clock_gettime),ALLOW_SYSCALL(__NR_close),')
    runtime=replace(runtime,'int main(int argc,char **argv){','static __attribute__((unused)) int unused_main(int argc,char **argv){')
    runtime=replace(runtime,'#include "apx_runtime.h"','#include "meter.h"\n#include "apx_runtime.h"')
    (folder/'observer.c').write_text(runtime+'\n#include "driver.inc"\n')
    (folder/'work.ssa').write_text(il)
    def call(*args):sp.run(args,cwd=folder,check=True,timeout=30)
    call(BUILD/'tools/qbe','-t','amd64_sysv','-o','work.s','work.ssa')
    call('/usr/bin/as','work.s','-o','work.o')
    call(os.getenv('CC','cc'),'-std=c99','-O2','-fno-pie','-DAPX_TCP_SERVER','-DMETER='+str(mode),'-I',ROOT/'runtime','-I',HERE,'-c','observer.c','-o','runtime.o')
    call('/usr/bin/ld','-dynamic-linker','/lib64/ld-linux-x86-64.so.2','-z','noexecstack','-z','relro','-z','now','-o',MODES[mode],BUILD/'apx_start.o','work.o','runtime.o','-lm','-lc')

def measure(source,fixture,expected,assets=None,rounds=9,select=()):
    bundle=json.loads(sp.check_output([APX,'bundle',source,'--json']))['source']
    names=re.findall(r'^F (\w+)',bundle,re.M)
    il=sp.check_output([APX,'emit-qbe',source],text=True)
    tagged=marked(il,names,select)
    runs=[]; modes={}
    with tempfile.TemporaryDirectory(dir=BUILD) as tmp:
        folder=Path(tmp)
        for index,mode in enumerate(MODES):
            build(folder,tagged if index else il,index)
            modes[mode]=sha((folder/mode).read_bytes())
        for i in range(-1,rounds):
            for mode in MODES[i%3:]+MODES[:i%3]:
                argv=[folder/mode]+([assets] if assets else [])
                with fixture.open('rb') as stdin,tempfile.TemporaryFile(dir=folder) as stdout:
                    p=sp.run(argv,stdin=stdin,stdout=stdout,stderr=sp.PIPE,timeout=4)
                    assert p.returncode==0,(p.returncode,p.stderr[:200])
                    stdout.seek(0);actual=stdout.read();assert actual==expected.read_bytes(),'wrong response'
                header,*lines=p.stderr.decode().splitlines()
                setup,cpu,fuel=map(int,header.split());stages={}
                for line in lines:
                    idx,*values=map(int,line.split())
                    stages[names[idx]]=dict(zip(('calls','cpu_ns','bytes','allocations','blocks','backing'),values,strict=True))
                assert bool(stages)==(mode!='control')
                if i>=0:runs.append(dict(round=i,mode=mode,setup_ns=setup,cpu_ns=cpu,fuel=fuel,stages=stages,output_sha=sha(actual)))
    assert len({r['fuel'] for r in runs})==1
    med={m:statistics.median(r['cpu_ns'] for r in runs if r['mode']==m) for m in MODES}
    return dict(ssa_sha=sha(il.encode()),input_sha=sha(fixture.read_bytes()),modes=modes,median_cpu_ns=med,runs=runs)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    for arg in ('source','fixture','expected'):p.add_argument(arg,type=Path)
    p.add_argument('--assets',type=Path);p.add_argument('--rounds',type=int,default=9)
    p.add_argument('--select',nargs='+',default=[])
    print(json.dumps(measure(**vars(p.parse_args()))))
