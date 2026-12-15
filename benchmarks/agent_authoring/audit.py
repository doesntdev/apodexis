"""Offline audit. Reads only receipts. No inference, compilation, or generated-program execution."""
from collections import Counter

from adapters import digest, guard, LIMITS, RELEASES
from astra import check_usage, check_route, source, MODEL, EFFORT, BASE, DEV, SCHEMA
from corpus import exact, wire, decode, schedule, tasks
from controls import oracle
from run import STUDY, RELEASE_HEADS, ATTEMPTS, PRECHECK, FILES, HERE, get, prompt, repair


def require(ok, context):
    if not ok:
        raise ValueError(context)


def positive(x):
    return type(x) is int and x > 0


def per_success(nums,n):
    return round(sum(nums)/n,2) if n else None


def model_record(intent,rec,text,seen):
    check_route(rec['route'])
    require(rec['status']=='completed' and positive(rec['ns']) and positive(rec['start_ns']), 'turn status/time')
    require(rec['thread'] and rec['turn'] and rec['thread'] not in seen and rec['turn'] not in seen, 'thread reuse')
    seen.update((rec['thread'],rec['turn']))
    fields=('thread','route','prompt_hash','request_hash','user_agent','start_ns')
    require(exact(intent,{k:rec[k] for k in fields}), 'intent binding')
    req=dict(threadId=rec['thread'],environments=[],model=MODEL,effort=EFFORT,
             input=[dict(type='text',text=text)],outputSchema=SCHEMA)
    require(digest(text)==rec['prompt_hash'] and digest(wire(req))==rec['request_hash'],'prompt/turn drift')
    require(len(rec['usage'])==1 and exact(rec['usage'][0]['total'],rec['usage'][0]['last']), 'ambiguous or missing usage')
    for event in rec['usage']:
        check_usage(event['total'])
        check_usage(event['last'])
    return source(rec['answer']), rec['usage'][-1]['total']


def native_trace(lane,t,src,r,tools):
    records=[]
    for j,item in enumerate(r.get('rpc',[]),1):
        q,a=item['request'],item['response']
        require(positive(item['ns']) and exact(q['id'],j) and exact(a['id'],j),'native call correlation')
        require(a['jsonrpc']==q['jsonrpc']=='2.0' and 'error' not in a,'native protocol')
        if j==1:
            require(q['method']=='initialize','missing initialize')
            continue
        reply=a['result'];v=reply['structuredContent']
        require(exact(decode(reply['content'][0]['text']),v) and reply['isError'] is (v['status']!='ok'),'native views')
        require(q['method']=='tools/call' and q['params']['name'].startswith('apodexis_'),'tool method')
        records.append((q['params']['name'].removeprefix('apodexis_'),q['params']['arguments'],v,item['ns']))
    prog=r['program']
    names=[x[0] for x in records]
    times={name:ns for name,_,_,ns in records}
    expected=[]
    if t['mode']=='edit':
        expected+=['save','edit','preview','commit_edit','inspect']
        original=''.join(t['starter']['apx'])
        if records:
            require(records[0][1]['source']==original and records[0][2]['tool']['version']==1,'wrong starter')
        if len(records)>1:
            require(exact(records[1][1],dict(name='base',expected_version=1,
                    changes=[dict(op='replace',symbol='adjust',source=src)])),'replacement source')
        if len(records)>=5:
            ed,preview,commit,inspect=[x[2] for x in records[1:5]]
            require(all(records[i][1]['edit_id']==ed['edit_id'] for i in (2,3)),'wrong draft')
            require(inspect['source']==prog and commit['tool']['version']==2 and not preview['contract_changed'], 'saved revision')
            require('apxs1:'+digest(prog)==preview['candidate_hash']==ed['candidate_hash']==commit['tool']['source_text_hash'], 'edit hash')
    else:
        require(src==prog,'authored source changed')
    expected+=['verify','format','compile']
    for name,params,result,ns in records:
        if name in ('verify','compile'):
            require(params=={'source':prog},'native source changed')
        if name=='format':
            require(params['source']==result['source']==records[names.index('verify')][2]['format']['response']['source'],'unstable formatting')
    cases=r['public']+r['hidden']
    if not cases:
        if names:
            require(names==expected[:len(names)] and records[-1][2]['status']=='error','unexplained native failure')
        else:
            require(guard(lane,src),'missing native receipts')
        return times
    expected+=['invoke']*len(cases)+['release']
    require(names==expected,'native method sequence')
    compile_index=names.index('compile')
    require(all(row[2]['status']=='ok' for row in records[:compile_index+1]), 'pre-execution failure')
    comp=records[compile_index][2]
    require(comp['source_text_hash']=='apxs1:'+digest(prog),'compiler source identity')
    if tools:
        for k,f in [('compiler','bin/apx-mcp'),('qbe','.build/tools/qbe'),('runtime','.build/apx_runtime.o'),('start','.build/apx_start.o')]:
            require(comp['toolchain'][k+'_sha256']==tools[f],'toolchain drift')
    for j,v in enumerate(cases,compile_index+1):
        _,params,out,ns=records[j]
        x=t['hidden' if 'replay' in v else 'public'][v['index']][0]
        require(exact(params,dict(artifact_id=comp['artifact_id'],input=x,limits=LIMITS)), 'wrong invoke')
        require(exact(v['seq'],j+2) and exact(v['ns'],ns) and v['ok'] is (out['status']=='ok'),'invocation identity')
        if v['ok']:
            require(exact(v['output'],out['output']) and exact(v['fuel'],out['fuel_used']),'native output or fuel')
            require(out['source_hash']==comp['source_hash'] and out['contract_hash']==comp['contract_hash'],'kernel drift')
    require(records[-1][1]=={'artifact_id':comp['artifact_id']} and records[-1][2]['released'] is True,'handle release')
    return times


def verify_eval(lane,t,src,r,tools=None):
    pub=r['public'];hidden=r['hidden']
    require(len(pub)<=len(t['public']), 'too many public runs')
    times={}
    if lane in RELEASES:
        times=native_trace(lane,t,src,r,tools)
    else:
        expected=src
        if t['mode']=='edit':
            before,_,after=t['starter'][lane]
            expected=before+src+'\n'+after
        if pub:
            require(r['program']==expected and not guard(lane,expected),'script assembly')
            if lane=='js':
                require(r['syntax']['exit']==0 and r['syntax']['ok'] is True,'JS syntax')
        for v in pub+hidden:
            if v['ok']:
                require(exact(v['exit'],0) and exact(decode(v['stdout']),v['output']),'script output')
            else:
                require(bool(v.get('error')),'missing error')
    for v in pub+hidden:
        require(positive(v['ns']) and type(v['ok']) is bool,'call timing/status')
    passed=True
    for i,v in enumerate(pub):
        require(passed and exact(v['index'],i),'public order')
        passed=v['ok'] and exact(v['output'],t['public'][i][1])
    locked=passed and len(pub)==len(t['public'])
    require(r['locked'] is locked,'incorrect lock')
    if not locked:
        require(not hidden and r['success'] is False and r['feedback'] and 'lock_hash' not in r, 'public/hidden boundary')
        require(not pub or not passed,'unexplained public stop')
        return dict(locked=False,success=False,stage='public' if pub else 'check',mismatches=0,runtime_errors=0,replay_drift=0)
    require(not r['feedback'] and digest(r['program'])==r['lock_hash'],'locked hash or feedback')
    n=len(t['hidden'])
    require(len(hidden)==n*2,'incomplete replay')
    mismatches=errors=drift=0
    for j,v in enumerate(hidden):
        i=j%n
        require(exact(v['index'],i) and exact(v['replay'],1+j//n),'case identity/order')
        if not v['ok']:
            errors+=1
        elif not exact(v['output'],t['hidden'][i][1]):
            mismatches+=1
        if j>=n and not exact([v.get(k) for k in ('ok','output','error','fuel')],
                              [hidden[i].get(k) for k in ('ok','output','error','fuel')]):
            drift+=1
    success=not (errors or mismatches or drift)
    require(r['success'] is success, 'incorrect score')
    return dict(locked=True,success=success,stage='held_out',mismatches=mismatches,runtime_errors=errors,
                replay_drift=drift,compile_ns=times.get('compile'),samples=[v['ns'] for v in hidden],
                fuel=[v['fuel'] for v in hidden if 'fuel' in v])


def audit(directory,sha):
    seal=get(directory/'complete.json')
    require(digest((directory/'protocol.json').read_bytes())==sha==seal['protocol']==get(directory/'freeze.json')['protocol'],'freeze')
    manifest={f.name:digest(f.read_bytes()) for f in directory.glob('*.json') if f.name!='complete.json'}
    require(exact(manifest,seal['files']),'file manifest')
    p=get(directory/'protocol.json')
    require(p['schema']==STUDY and p['model']==MODEL and p['effort']==EFFORT and p['base']==BASE and p['developer']==DEV,'model protocol')
    require(exact(p['releases'],RELEASE_HEADS) and exact(p['response'],SCHEMA) and exact(p['limits'],LIMITS),'release or limits')
    require(exact(p['tasks'],tasks()) and exact(p['rows'],schedule()) and exact(p['attempt_cap'],ATTEMPTS),'corpus or schedule changed')
    require(p['bindings']['files']=={f:digest((HERE/f).read_bytes()) for f in FILES},'frozen harness changed')
    for lane in RELEASES:
        docs=[]
        for item in p['references'][lane]['rpc']:
            if item['request']['method']=='resources/read':
                uri=item['request']['params']['uri'];res=item['response']['result']['contents'][0]
                require(res['uri']==uri and digest(res['text'])==p['bindings']['binaries'][lane]['resources/'+uri.split('/')[-1]+'.md'],'served guide drift')
                docs.append(res['text'])
        require(len(docs)==3 and '\n'.join(docs)==p['guides'][lane],'missing guidance')
    require(len(p['prompts'])==40,'prompt set')
    for name,t in p['tasks'].items():
        for x,y in t['public']+t['hidden']:
            require(exact(oracle(name,x),y),'incorrect fixture')
    seen=set();result=[]
    required={'protocol.json','freeze.json','preflight-intent.json','preflight-model.json'}
    pre=get(directory/'preflight-model.json')
    answer,u=model_record(get(directory/'preflight-intent.json'),pre,PRECHECK,seen)
    require(answer=='ready-41' and p['preflight']==PRECHECK,'preflight')
    prev=pre['start_ns']
    for row in schedule():
        label=format(row['id'],'03');k=row['task'];lane=row['lane'];t=p['tasks'][k]
        file=label+'-done.json';required.add(file);done=get(directory/file)
        require(exact(row,done['row']) and 1<=len(done['hashes'])<=ATTEMPTS, 'schedule binding '+label)
        base=text=prompt(t,lane,p['guides'])
        require(base==p['prompts'][k+'/'+lane],'initial prompt')
        attempts=[];tokens=Counter(); model_ns=adapter_ns=0
        for j,hashes in enumerate(done['hashes'],1):
            require(set(hashes)=={'intent','model','evaluation'},'attempt record set')
            records={}
            for what,sha256 in hashes.items():
                file=f'{label}-{j}-{what}.json';required.add(file)
                require(manifest[file]==sha256,'attempt binding')
                records[what]=get(directory/file)
            m=records['model'];ev=records['evaluation'];v=ev['evaluation']
            require(m['user_agent']==pre['user_agent'] and m['start_ns']>prev, 'client/chronology')
            prev=m['start_ns']
            src,usage=model_record(records['intent'],m,text,seen)
            require(exact(ev['row'],row) and exact(ev['attempt'],j) and ev['source']==src and ev['source_hash']==digest(src)
                    and exact(ev['source_bytes'],len(src.encode())) and positive(ev['observed_ns']),'proposal binding')
            verdict=verify_eval(lane,t,src,v,p['bindings']['binaries'].get(lane))
            require(verdict['stage']==v['stage'],'outcome classification')
            attempts.append(verdict['stage']);tokens.update(usage);model_ns+=m['ns'];adapter_ns+=ev['observed_ns']
            if j<len(done['hashes']):
                text=repair(base,src,v)
        require(verdict['locked'] or len(attempts)==ATTEMPTS,'early stop')
        result.append(dict(**row,mode=t['mode'],attempts=attempts,usage=dict(tokens),model_ns=model_ns,
                           adapter_ns=adapter_ns,source_bytes=ev['source_bytes'],program_bytes=len(v['program'].encode()),
                           source_hash=ev['source_hash'],**verdict))
    require(required==set(manifest),'missing or extra evidence')
    require(seal['completed_ns']>prev>p['started_ns'],'time bounds')
    return dict(protocol=sha,model=MODEL,effort=EFFORT,preflight=u,trials=result,harness=p['harness'],
                seal=digest((directory/'complete.json').read_bytes()),elapsed_s=round((seal['completed_ns']-pre['start_ns'])/1e9,2))
