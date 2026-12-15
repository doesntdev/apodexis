"""Local adapters. Guest code never runs in the observer. Only public failures produce feedback."""
import ast
import contextlib
import hashlib
import os
from pathlib import Path
import re
import signal
import subprocess as sp
import tempfile
import time
from typing import Any

from corpus import decode, exact, wire

ROOT = Path(__file__).resolve().parents[2]
RELEASES = {'apx': '927a861', 'prior': '3cdb1c0'}
LIMITS = dict(fuel=1_000_000, max_input_bytes=65536, max_output_bytes=65536)
PY_LIBS = 'csv io re math decimal datetime calendar hashlib base64 binascii collections functools itertools string json'.split()
BWRAP = ['/usr/bin/bwrap','--unshare-all','--die-with-parent','--new-session','--cap-drop','ALL',
         '--ro-bind','/usr','/usr','--symlink','usr/lib','/lib','--symlink','usr/lib','/lib64',
         '--proc','/proc','--dev','/dev','--tmpfs','/tmp','--clearenv','--setenv','LANG','C.UTF-8',
         '--setenv','TZ','UTC','--chdir','/tmp']
PY_RUN = '''import sys,json
x=json.load(sys.stdin)
exec(compile(x['src'],'<candidate>','exec'),s:={})
print(json.dumps(s['main'](x['input']),allow_nan=False,ensure_ascii=True))'''
JS_RUN = '''const req=JSON.parse(require('node:fs').readFileSync(0,'utf8'));
const vm=require('node:vm');
const scope=vm.createContext({Buffer,require: k=>{if(k==='crypto'||k==='node:crypto')return require(k);throw Error('module unavailable');}}, {codeGeneration:{strings:false,wasm:false}});
const f=new vm.Script('"use strict";\\n'+req.src+'\\n;main',{filename:'candidate.js'}).runInContext(scope);
const y=f(req.input);
if (y===undefined || y instanceof Promise || (y && typeof y.then==='function')) throw Error('synchronous JSON result required');
console.log(JSON.stringify(y));'''


def digest(b):
    return hashlib.sha256(b if isinstance(b,bytes) else b.encode()).hexdigest()


def app(lane):
    base = Path(os.environ.get('APX_RELEASES',Path.home()/'.local/share/apodexis'))
    return base.resolve()/RELEASES[lane]


def guard(lane,source):
    if not source.strip() or len(source.encode()) > 65536 or '\0' in source:
        return 'Expected nonempty UTF-8 source <= 65536 bytes without raw NUL.'
    if lane == 'py':
        try:
            tree = ast.parse(source)
            compile(tree, '<candidate>', 'exec')
        except (SyntaxError,ValueError,RecursionError) as e:
            return str(e)[:500]
        for n in ast.walk(tree):
            if isinstance(n,(ast.Import,ast.ImportFrom)):
                libs = [a.name for a in n.names] if isinstance(n,ast.Import) else [n.module]
                if getattr(n,'level',0) or not set(libs) <= set(PY_LIBS):
                    return 'Import outside the allowed standard library.'
            if isinstance(n,ast.Name) and n.id in {'open','eval','exec','compile','globals','locals','input',
                  'vars','getattr','setattr','delattr','dir','breakpoint','help','print','exit','quit','__import__'}:
                return 'Unavailable builtin: '+n.id
            if isinstance(n,ast.Attribute) and n.attr.startswith('__') or isinstance(n,ast.Name) and n.id.startswith('__'):
                return 'Dunder access unavailable.'
    if lane == 'js':
        if re.search(r'\b(import|export|process|globalThis|eval|Function|WebAssembly|fetch|console|Deno|Bun)\b',source):
            return 'Forbidden JavaScript host or module syntax; return the value from main.'
        if re.search(r'''\brequire\b(?!\s*\(\s*['"](?:node:)?crypto['"]\s*\))''',source):
            return 'Only require("node:crypto") supported.'
    return ''


def limits(native=False):
    return ['/usr/bin/prlimit','--core=0','--nofile=96','--cpu='+('40' if native else '2'),
            '--as='+str((2048 if native else 1536)*1024**2),'--fsize='+str((32 if native else 1)*1024**2),'--']


def usage(u):
    return dict(cpu_us=round((u.ru_utime+u.ru_stime)*1e6),peak_kib=u.ru_maxrss)


def reap(p, kill=False):
    if kill:
        with contextlib.suppress(ProcessLookupError):
            os.killpg(p.pid,signal.SIGKILL)
    _,s,u = os.wait4(p.pid,0)
    p.returncode=os.waitstatus_to_exitcode(s)
    return usage(u)


@contextlib.contextmanager
def deadline(seconds):
    def expired(*_):
        raise TimeoutError('adapter deadline')
    old=signal.signal(signal.SIGALRM,expired)
    signal.setitimer(signal.ITIMER_REAL,seconds)
    try:
        yield
    finally:
        signal.setitimer(signal.ITIMER_REAL,0)
        signal.signal(signal.SIGALRM,old)


def script(lane,source,x,syntax=False):
    why=guard(lane,source)
    if why:
        return dict(ok=False,error=why,stage='check')
    if lane=='py':
        cmd=['/usr/bin/python3','-ISB','-c',PY_RUN]
    elif lane=='js':
        cmd=['/usr/bin/node','--permission','--max-old-space-size=96']+(['--check','-'] if syntax else ['-e',JS_RUN])
    else:
        raise ValueError(lane)
    raw=(source if syntax else wire(dict(src=source,input=x))).encode()
    with tempfile.TemporaryFile() as out, tempfile.TemporaryFile() as err, tempfile.TemporaryFile() as inp:
        inp.write(raw);inp.seek(0)
        start=time.perf_counter_ns()
        p=sp.Popen(limits()+BWRAP+['--']+cmd,stdin=inp,stdout=out,stderr=err,env={},start_new_session=True)
        try:
            with deadline(5):
                cost=reap(p)
        except TimeoutError:
            cost=reap(p,True)
        elapsed=time.perf_counter_ns()-start
        out.seek(0);err.seek(0)
        stdout=out.read(65537);stderr=err.read(4096).decode(errors='replace')
        if stderr.startswith(('bwrap:', 'prlimit:', '/usr/bin/node: error while loading')):
            raise RuntimeError('runner unavailable: '+stderr[:200])
        r=dict(ok=False,ns=elapsed,exit=p.returncode,stdout=stdout.decode(errors='replace'),stderr=stderr,**cost)
        if p.returncode or len(stdout)>65536:
            r['error']=stderr[:850] or 'Output bound or process exit '+str(p.returncode)
        elif syntax:
            r['ok']=True
        else:
            try:
                r['output']=decode(stdout)
                wire(r['output']).encode()
                r['ok']=True
            except (ValueError,UnicodeError,RecursionError):
                r['error']='Expected one valid JSON result.'
        return r


class Native:
    p: Any
    def __init__(self,lane,library,trace):
        self.trace=trace
        self.seq=0
        self.command=limits(True)+[str(app(lane)/'bin/apx-mcp'),'--library',str(library)]

    def __enter__(self):
        self.err=tempfile.TemporaryFile()
        self.p=sp.Popen(self.command,stdin=sp.PIPE,stdout=sp.PIPE,stderr=self.err,env={'PATH':'/usr/bin'},
                        start_new_session=True)
        assert self.p.stdin and self.p.stdout
        try:
            self.rpc('initialize',{})
            self.p.stdin.write(b'{"jsonrpc":"2.0","method":"notifications/initialized"}\n')
            self.p.stdin.flush()
        except BaseException:
            self.__exit__(True,None,None)
            raise
        return self

    def __exit__(self,typ,*_):
        try:
            self.p.stdin.close()
            with deadline(5):
                self.trace['native_resources']=reap(self.p,bool(typ))
        except (TimeoutError,BrokenPipeError):
            self.trace['native_resources']=reap(self.p,True)
            raise
        finally:
            self.err.close();self.p.stdout.close()
        if self.p.returncode and not typ:
            raise RuntimeError('MCP process exited abnormally')

    def rpc(self,method,params):
        self.seq+=1
        req=dict(jsonrpc='2.0',method=method,params=params,id=self.seq)
        with deadline(15):
            start=time.perf_counter_ns()
            self.p.stdin.write(wire(req).encode()+b'\n');self.p.stdin.flush()
            raw=self.p.stdout.readline(2**20+1)
            ns=time.perf_counter_ns()-start
        if not raw.endswith(b'\n') or len(raw)>2**20:
            raise RuntimeError('MCP missing/oversized reply')
        msg=decode(raw)
        if not exact(msg.get('id'),self.seq) or 'result' not in msg:
            raise RuntimeError('MCP RPC failure: '+str(msg.get('error'))[:200])
        self.trace.setdefault('rpc',[]).append(dict(request=req,response=msg,ns=ns))
        return msg['result']

    def call(self,method,**kw):
        reply=self.rpc('tools/call',dict(name='apodexis_'+method,arguments=kw))
        data=reply['structuredContent']
        if (not exact(data,decode(reply['content'][0]['text'])) or
                reply['isError'] is not (data['status']!='ok')):
            raise ValueError('divergent native response')
        return data


def reference(lane):
    trace={}
    with tempfile.TemporaryDirectory() as lib, Native(lane,lib,trace) as n:
        tools=n.rpc('tools/list',{})['tools']
        resources=n.rpc('resources/list',{})['resources']
        docs=[]
        for name in ('language','types','stdlib'):
            uri='apodexis://spec/'+name
            assert uri in {r['uri'] for r in resources}
            text=n.rpc('resources/read',dict(uri=uri))['contents'][0]['text']
            assert text.encode()==(app(lane)/'resources'/(name+'.md')).read_bytes()
            docs.append(text)
        assert {'apodexis_verify','apodexis_invoke','apodexis_commit_edit'} <= {t['name'] for t in tools}
    return '\n'.join(docs),trace


def diagnostic(r):
    return wire(r.get('check',{}).get('diagnostics') or r.get('diagnostic') or
                r.get('test') or r.get('error') or r.get('diagnostics') or 'Validation rejected')[:1400]


def checked(v):
    if v['status']!='ok':
        raise RuntimeError('Known-good control failed: '+diagnostic(v))
    return v


def native_program(n,t,source,r):
    if t['mode']=='edit':
        original=''.join(t['starter']['apx'])
        checked(n.call('save',name='base',description='Synthetic starter',source=original,mutation_id='first'))
        d=n.call('edit',name='base',expected_version=1,changes=[dict(op='replace',symbol='adjust',source=source)])
        if d['status']!='ok':
            return None,diagnostic(d)
        args=dict(name='base',expected_version=1,edit_id=d['edit_id'])
        pr=n.call('preview',**args)
        if pr['status']!='ok' or pr['contract_changed']:
            return None,diagnostic(pr)
        meta=checked(n.call('commit_edit',**args,mutation_id='second'))['tool']
        assert meta['version']==2 and meta['source_text_hash']==pr['candidate_hash']
        source=checked(n.call('inspect',name='base',version=2))['source']
        assert 'apxs1:'+digest(source)==meta['source_text_hash']
        r['edit']=dict(version=2,hash=meta['source_text_hash'])
    r['program']=source
    v=n.call('verify',source=source)
    if v['status']!='ok':
        return None,diagnostic(v)
    fmt=v['format']['response']['source']
    if checked(n.call('format',source=fmt))['source']!=fmt:
        return None,'Not canonically stable.'
    artifact=n.call('compile',source=source)
    if artifact['status']!='ok':
        return None,diagnostic(artifact)
    assert artifact['source_text_hash']=='apxs1:'+digest(source)
    return artifact['artifact_id'],''


def evaluate(lane,t,source):
    r: dict = dict(locked=False,success=False,stage='check',feedback='',public=[],hidden=[],program=source)
    r['feedback']=guard(lane,source)
    if r['feedback']:
        return r
    with contextlib.ExitStack() as stack:
        if lane in RELEASES:
            tmp=stack.enter_context(tempfile.TemporaryDirectory())
            n=stack.enter_context(Native(lane,tmp,r))
            artifact,r['feedback']=native_program(n,t,source,r)
            if not artifact:
                return r
            def execute(x):
                v=n.call('invoke',artifact_id=artifact,input=x,limits=LIMITS)
                item=dict(ok=v['status']=='ok',ns=r['rpc'][-1]['ns'],seq=n.seq)
                if item['ok']:
                    item.update(output=v['output'],fuel=v['fuel_used'])
                else:
                    item['error']=diagnostic(v)
                return item
        else:
            if t['mode']=='edit':
                if lane=='py':
                    body=ast.parse(source).body
                    if len(body)!=1 or not isinstance(body[0],ast.FunctionDef) or body[0].name!='adjust':
                        r['feedback']='Return only the adjust function definition.'
                        return r
                elif not re.match(r'^\s*function\s+adjust\s*\(',source) or re.search(r'\bmain\b',source):
                    r['feedback']='Return only function adjust; do not refer to main.'
                    return r
                prefix,_,suffix=t['starter'][lane]
                source=prefix+source+'\n'+suffix
                r['program']=source
            r['feedback']=guard(lane,source)
            if r['feedback']:
                return r
            if lane=='js':
                r['syntax']=script(lane,source,None,True)
                if not r['syntax']['ok']:
                    r['feedback']=r['syntax']['error']
                    return r
            def execute(x):
                return script(lane,source,x)
        r['stage']='public'
        for i,(x,y) in enumerate(t['public']):
            out=execute(x)
            r['public'].append(dict(index=i,**out))
            if not out['ok'] or not exact(out['output'],y):
                r['feedback']=('Public example '+str(i+1)+': '+(out.get('error') or 'received '+wire(out['output'])))[:1400]
                break
        if not r['feedback']:
            r['stage']='held_out'
            r['locked']=True
            r['lock_hash']=digest(r['program'])
            for repeat in (1,2):
                for i,(x,y) in enumerate(t['hidden']):
                    out=execute(x)
                    r['hidden'].append(dict(replay=repeat,index=i,**out))
            r['success']=all(v['ok'] and exact(v['output'],t['hidden'][v['index']][1]) for v in r['hidden'])
        if lane in RELEASES:
            assert checked(n.call('release',artifact_id=artifact))['released']
    return r
