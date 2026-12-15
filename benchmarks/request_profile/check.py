"""A nested native call must be charged once and every response must be checked."""
import json,subprocess as sp,sys,tempfile
from pathlib import Path
with tempfile.TemporaryDirectory(dir='.build') as tmp:
    path=Path(tmp);src=path/'probe.apx'
    src.write_text('M probe\nF say value:str->i64\n  R (cli_print value)\nF main args:[str]->i64\n  C (cli_read 16)\n    err why\n      R 1\n    ok data\n      R (say (str_i64 (# data)))\n')
    (path/'input').write_bytes(b'abcd');(path/'expected').write_bytes(b'4')
    args=[sys.executable,'-B','benchmarks/request_profile/measure.py',src,path/'input',path/'expected','--rounds','3']
    p=sp.run(args,capture_output=True,timeout=30)
    assert p.returncode==0,p.stderr[-650:]
    receipt=json.loads(p.stdout);assert len(receipt['runs'])==9
    for row in receipt['runs']:
        assert row['cpu_ns']>0 and row['fuel']>0
        if row['mode']=='timed':
            assert row['stages']['say']['calls']==1 and row['stages']['main']['bytes']>0
            assert sum(f['cpu_ns'] for f in row['stages'].values())<=row['cpu_ns']
    (path/'expected').write_bytes(b'9')
    p=sp.run(args,capture_output=True,timeout=30)
    assert p.returncode!=0 and b'wrong response' in p.stderr
print('Native CPU and arena accounting, nested calls, fuel and wrong-output rejection PASS')
