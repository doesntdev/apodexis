"""One isolated, non-interactive GPT-6.3 Astra turn via the installed Codex app server."""
import contextlib
import os
from pathlib import Path
import re
import signal
import subprocess as sp
import tempfile
import time
import tomllib
from typing import Any

from corpus import wire, decode, exact
from adapters import deadline, digest

MODEL='gpt-6.3-astra'
EFFORT='medium'
SCHEMA={'type':'object','properties':{'source':{'type':'string'}},'required':['source'],'additionalProperties':False}
BASE='You solve bounded programming tasks. No tools. Only return the JSON requested.'
DEV='Do not access any external data.'
BANNED=('shell_tool','unified_exec','multi_agent','apps','plugins','browser_use','computer_use',
        'memories','skill_search','image_generation','view_image')


def invocation():
    cfg=Path.home()/'.codex/config.toml'
    opts=tomllib.loads(cfg.read_text()) if cfg.exists() else {}
    if any(opts.get(k) for k in ('model_provider','model_providers','notify','hooks','model_instructions_file',
                                'developer_instructions','chatgpt_base_url')):
        raise ValueError('Configuration outside the qualified Codex profile')
    cmd=['/usr/bin/codex','app-server','--stdio','-c','web_search="disabled"','-c',f'model="{MODEL}"',
         '-c',f'model_reasoning_effort="{EFFORT}"']
    for flag in BANNED:
        cmd.extend(['--disable',flag])
    cmd.extend(['--enable','skip_host_skill_discovery'])
    for name in sorted(opts.get('mcp_servers',{})):
        if not re.fullmatch('[a-zA-Z0-9_-]+',name):
            raise ValueError('unqualified MCP name')
        cmd+=['-c',f'mcp_servers.{name}.enabled=false']
    return cmd


def check_route(t):
    expected=dict(model=MODEL,modelProvider='openai',reasoningEffort=EFFORT,ephemeral=True,
                  sandbox='readOnly',instructionSources=[],account='chatgpt',fallback=False)
    if not exact(t,expected):
        raise ValueError('Unexpected route or context')


def check_usage(u):
    keys=['inputTokens','outputTokens','totalTokens','cachedInputTokens','reasoningOutputTokens']
    if (not all(type(u.get(k)) is int and u[k]>=0 for k in keys) or
            u['inputTokens']+u['outputTokens']!=u['totalTokens'] or not u['inputTokens'] or not u['outputTokens'] or
            u['cachedInputTokens']>u['inputTokens'] or u['reasoningOutputTokens']>u['outputTokens']):
        raise ValueError('Missing/inconsistent token usage')


def source(text):
    v=decode(text)
    if not isinstance(v,dict) or set(v)!={'source'} or type(v['source']) is not str:
        raise ValueError('Expected one source string')
    v['source'].encode()
    return v['source']


class Astra:
    p: Any

    def __enter__(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.path=self.tmp.name
        self.args=invocation()
        self.p=sp.Popen(self.args,stdin=sp.PIPE,stdout=sp.PIPE,stderr=sp.DEVNULL,cwd=self.path,
                        env={k:os.environ[k] for k in ('HOME','PATH','USER','LANG','TMPDIR') if k in os.environ},
                        start_new_session=True)
        self.seq=0
        self.seen=set()
        self.pending=[]
        self.events=[]
        try:
            with deadline(60):
                hello=self.rpc('initialize',dict(clientInfo=dict(name='apx_authoring',title='Apodexis authoring evaluation',
                    version='1.0.0'),capabilities=dict(experimentalApi=True)))
                self.agent=hello['userAgent']
                self.send(dict(method='initialized',params={}))
                self.account=self.rpc('account/read',dict(refreshToken=False))['account']['type']
                if self.account!='chatgpt':
                    raise RuntimeError('ChatGPT account required')
                models=self.rpc('model/list',dict(limit=100,modelProvider='openai'))['data']
                if not any(r['model']==r['id']==MODEL for r in models):
                    raise RuntimeError('Requested model unavailable')
        except BaseException:
            self.__exit__(True,None,None)
            raise
        return self

    def __exit__(self,typ,*_):
        with contextlib.suppress(BrokenPipeError):
            self.p.stdin.close()
        try:
            status=self.p.wait(timeout=5)
        except sp.TimeoutExpired:
            with contextlib.suppress(ProcessLookupError):
                os.killpg(self.p.pid,signal.SIGKILL)
            status=self.p.wait(timeout=5)
        finally:
            self.p.stdout.close()
            self.tmp.cleanup()
        if status and not typ:
            raise RuntimeError('Codex subprocess exited with '+str(status))

    def send(self,obj):
        self.p.stdin.write(wire(obj).encode()+b'\n');self.p.stdin.flush()

    def read(self):
        line=self.p.stdout.readline(2**21)
        if not line.endswith(b'\n'):
            raise RuntimeError('Codex response missing/too large')
        msg=decode(line)
        method=msg.get('method')
        if method in ('model/rerouted','configWarning','error') or 'error' in msg:
            reason=msg.get('error',msg.get('params',{}).get('error',{}))
            self.events.append(dict(event=method or 'rpc_error',code=reason.get('code'),
                                     message_hash=digest(wire(reason))))
            raise RuntimeError('Codex refused or changed route: '+str(method or reason.get('code'))+' '+str(reason.get('message',''))[:220])
        if method and 'id' in msg:
            raise RuntimeError('No external calls allowed')
        if method in ('item/started','item/completed'):
            item=msg['params']['item']
            if item['type'] not in ('userMessage','agentMessage','reasoning'):
                raise RuntimeError('Unexpected tool or context event: '+item['type'])
        return msg

    def rpc(self,method,params):
        self.seq+=1
        self.send(dict(method=method,id=self.seq,params=params))
        while True:
            m=self.read()
            if 'id' in m:
                if not exact(m['id'],self.seq) or 'result' not in m:
                    raise RuntimeError('Wrong RPC reply')
                return m['result']
            if m.get('method') in ('turn/started','turn/completed','thread/tokenUsage/updated','item/completed'):
                if method!='turn/start':
                    raise RuntimeError('Unexpected out-of-order event')
                self.pending.append(m)

    def propose(self,prompt,on_dispatch):
        self.events=[]
        with deadline(90):
            t=self.rpc('thread/start',dict(model=MODEL,modelProvider='openai',cwd=self.path,
                allowProviderModelFallback=False,ephemeral=True,approvalPolicy='never',environments=[],
                selectedCapabilityRoots=[],sandbox='read-only',baseInstructions=BASE,developerInstructions=DEV))
            route=dict(model=t['model'],modelProvider=t['modelProvider'],reasoningEffort=t['reasoningEffort'],
                       ephemeral=t['thread']['ephemeral'],sandbox=t['sandbox']['type'],
                       instructionSources=t.get('instructionSources',[]),account=self.account,fallback=False)
            check_route(route)
            tid=t['thread']['id']
            if tid in self.seen or t['thread'].get('turns') or t['sandbox'].get('networkAccess'):
                raise RuntimeError('Not an isolated thread')
            self.seen.add(tid)
            request=dict(threadId=tid,environments=[],model=MODEL,effort=EFFORT,
                         input=[dict(type='text',text=prompt)],outputSchema=SCHEMA)
            intent=dict(thread=tid,route=route,prompt_hash=digest(prompt),request_hash=digest(wire(request)),
                        user_agent=self.agent,start_ns=time.time_ns())
            on_dispatch(intent)
        with deadline(240):
            start=time.perf_counter_ns()
            opened=self.rpc('turn/start',request)['turn']
            turn=opened['id']
            self.events.append(dict(turn=turn,thread=tid))
            answers=[];tokens=[];user_count=0;started=opened['status']=='inProgress'
            while True:
                msg=self.pending.pop(0) if self.pending else self.read()
                method=msg.get('method');v=msg.get('params',{})
                if method not in ('turn/started','item/completed','thread/tokenUsage/updated','turn/completed'):
                    continue
                if v['threadId']!=tid or v.get('turnId',v.get('turn',{}).get('id'))!=turn:
                    raise RuntimeError('Wrong turn identity')
                if method=='turn/started':
                    started=True
                if method=='item/completed':
                    item=v['item']
                    if item['type']=='userMessage':
                        user_count+=1
                        if [z.get('text') for z in item['content']]!=[prompt]:
                            raise RuntimeError('User input changed in transport')
                    if item['type']=='agentMessage' and item.get('phase')=='final_answer':
                        answers.append(item['text'])
                        self.events.append(dict(final=item['text']))
                elif method=='thread/tokenUsage/updated':
                    tokens.append(v['tokenUsage'])
                    self.events.append(dict(usage=v['tokenUsage']))
                elif method=='turn/completed':
                    status=v['turn']['status']
                    self.events.append(dict(status=status))
                    break
            ns=time.perf_counter_ns()-start
        if not started or user_count!=1 or len(answers)!=1 or not tokens or status!='completed':
            raise RuntimeError('Missing final, usage, or completion: '+str((started,user_count,len(answers),len(tokens),status)))
        check_usage(tokens[-1]['total'])
        return dict(**intent,turn=turn,status=status,usage=tokens,answer=answers[0],ns=ns)
