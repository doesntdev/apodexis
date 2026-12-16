"""Optional one-shot CLI study. No builds, downloads, remotes or model use."""
from collections import defaultdict
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import platform
import statistics
import subprocess
import sys
import time

import tiktoken
from fixtures import HERE, CASES, workloads, checked, encode
from test_batch import commands

FILES = {'Apodexis':'validator.apx', 'Python':'validator.py', 'Java':'Validator.java'}
NAMES = tuple(FILES)
ROUNDS, WARMUPS = 9, 3


def digest(data):
    return hashlib.sha256(data).hexdigest()


def check(condition, message):
    if not condition:
        raise ValueError(message)


def sources():
    check(tiktoken.__version__ == '0.14.0', 'Install tiktoken 0.14.0')
    enc = tiktoken.get_encoding('o200k_base')
    result = {}
    for name, file in FILES.items():
        raw = (HERE/file).read_bytes()
        text = raw.decode()
        result[name] = dict(sha256=digest(raw), bytes=len(raw), tokens=len(enc.encode_ordinary(text)),
                            nonblank=sum(bool(line.strip()) for line in text.splitlines()))
    return result


def schedule():
    sizes = [1, 51, 5100]
    for r in range(ROUNDS):
        shift = r % len(sizes)
        for count in sizes[shift:] + sizes[:shift]:
            start = (r + sizes.index(count)) % len(NAMES)
            for name in NAMES[start:] + NAMES[:start]:
                yield r, count, name


def artifacts():
    programs = commands()
    jars = [Path(f) for f in os.environ['JACKSON'].split(os.pathsep)]
    paths = [Path(programs[k][0]) for k in FILES] + jars + [
        Path(os.environ['BATCH_BUILD'])/'Validator.class', Path(os.environ['APX']),
        Path(os.environ['JAVA_HOME'])/'bin/javac']
    check(len({p.name for p in paths}) == len(paths), 'ambiguous artifact')
    return {p.name:digest(p.read_bytes()) for p in paths}


def bound_inputs():
    files = [HERE/f for f in ('measure.py','test_batch.py','fixtures.py')] + [CASES]
    return {p.name:digest(p.read_bytes()) for p in files}


def protocol(cpu):
    cpuinfo = Path('/proc/cpuinfo').read_text().split('model name',1)[1].splitlines()[0].strip(': \t')
    gov = Path(f'/sys/devices/system/cpu/cpu{cpu}/cpufreq/scaling_governor')
    def version(cmd):
        return subprocess.check_output([cmd,'--version'],text=True,stderr=subprocess.STDOUT).splitlines()[0]
    return dict(schema=1, cpu=cpu, cpu_model=cpuinfo, governor=gov.read_text().strip() if gov.exists() else None,
                linux=platform.release(), libc=platform.libc_ver(), python=version(commands()['Python'][0]),
                java=version(commands()['Java'][0]), artifacts=artifacts(), files=bound_inputs(), sources=sources(),
                tokenizer='o200k_base', tiktoken=tiktoken.__version__, rounds=ROUNDS, warmups=WARMUPS,
                inputs={str(n):dict(input_sha256=digest(data),expected_sha256=digest(want),bytes=len(data))
                        for n,data,want in workloads()})


def verify(report):
    p = report['protocol']
    rows = report['rows']
    plan = list(schedule())
    check(len(rows) == len(plan), 'incomplete measurement')
    check(p['rounds'] == ROUNDS and p['warmups'] == WARMUPS, 'sampling policy')
    check(p['sources'] == sources() and p['files'] == bound_inputs(), 'source drift')
    check(p['tokenizer']=='o200k_base' and p['tiktoken']==tiktoken.__version__, 'tokenizer drift')
    check(digest(encode(p)) == report['protocol_sha256'], 'protocol changed')
    groups = defaultdict(list)
    fixtures = {n:(digest(data),digest(want)) for n,data,want in workloads()}
    for row,(r,n,name) in zip(rows,plan):
        check((row['round'],row['count'],row['name']) == (r,n,name), 'order or identity')
        check((row['input_sha256'],row['output_sha256'])==fixtures[n], 'fixture mismatch')
        check(type(row['elapsed_ns']) is int and row['elapsed_ns'] > 0, 'invalid elapsed')
        groups[n,name].append(row['elapsed_ns'])
    stats = []
    for n,name in sorted(groups):
        xs = groups[n,name]
        check(len(xs)==ROUNDS, 'repetition count')
        stats.append(dict(count=n,name=name,median_ns=statistics.median(xs),min_ns=min(xs),max_ns=max(xs)))
    if 'summary' in report:
        check(report['summary']==stats,'summary mismatch')
    return stats


def measure(directory, cpu):
    os.sched_setaffinity(0,{cpu})
    check(os.sched_getaffinity(0)=={cpu}, 'unexpected affinity')
    directory.mkdir(mode=0o700, parents=True, exist_ok=False)
    p = protocol(cpu)
    commands_by_name = commands()
    inputs = {n:(data,want) for n,data,want in workloads()}
    (directory/'protocol.json').write_bytes(encode(p))
    run = dict(protocol=p, protocol_sha256=digest(encode(p)), utc=datetime.now(timezone.utc).isoformat(),
               load_start=os.getloadavg(), rows=[])
    def sample(n, name):
        cmd = commands_by_name[name]
        data, want = inputs[n]
        start = time.perf_counter_ns()
        proc = subprocess.run(cmd, input=data, capture_output=True, env={'LANG':'C.UTF-8'}, timeout=20)
        elapsed = time.perf_counter_ns()-start
        check(proc.returncode==0 and not proc.stderr, f'{name} failed: {proc.stderr[:180]}')
        got = checked(proc.stdout,want)
        return dict(count=n,name=name,elapsed_ns=elapsed,input_sha256=digest(data),output_sha256=digest(got))
    with (directory/'observations.jsonl').open('xb') as journal:
        for r,n,name in schedule():
            if r<WARMUPS:
                journal.write(encode(dict(warmup=r,**sample(n,name)))+b'\n')
        for r,n,name in schedule():
            row = dict(round=r,**sample(n,name))
            journal.write(encode(row)+b'\n')
            journal.flush()
            run['rows'].append(row)
    run['load_end'] = os.getloadavg()
    check(encode(protocol(cpu)) == encode(p), 'toolchain or host changed')
    run['summary'] = verify(run)
    (directory/'results.json').write_bytes(json.dumps(run, indent=2,sort_keys=True).encode()+b'\n')
    return run


if __name__ == '__main__':
    if len(sys.argv)==4 and sys.argv[1]=='measure':
        result = measure(Path(sys.argv[2]),int(sys.argv[3]))
    elif len(sys.argv)==3 and sys.argv[1]=='verify':
        result = json.loads(Path(sys.argv[2]).read_bytes())
    else:
        sys.exit('measure.py measure NEW_DIRECTORY CPU | verify RESULTS_FILE')
    print('Source:',result['protocol']['sources'])
    for item in verify(result):
        print(item['count'],item['name'],*[round(item[k]/1e6,3) for k in ('median_ns','min_ns','max_ns')])
