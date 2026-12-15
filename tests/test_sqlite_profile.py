"""Use a disposable database, real operator policies and both CLI binaries."""
import hashlib
import json
import os
from pathlib import Path
import sqlite3
import subprocess
import tempfile

with tempfile.TemporaryDirectory(dir=Path('.build').resolve()) as root:
    tmp = Path(root)
    db = tmp / 'sample.db'
    with sqlite3.connect(db) as con:
        con.execute('CREATE TABLE sample(id INTEGER PRIMARY KEY, label TEXT)')
        con.executemany('INSERT INTO sample VALUES (?,?)', [(1,'alpha'), (2,'零'), (3,'demo')])
    con.close()
    db.chmod(0o600)
    before = hashlib.sha256(db.read_bytes()).hexdigest()
    policy = json.loads(Path('examples/stdlib/sqlite-policy.json').read_text())
    policy['sqlite']['path'] = str(db)
    request = {'query':'by_id','params':{'id':1}}
    command = os.environ.get('APX_TEST_SQLITE', 'bin/apodexis-sqlite')

    def run(data, *, profile=True, enabled=True, invalid_policy=False):
        (tmp/'input.json').write_text(json.dumps(json.dumps(data)))
        (tmp/'policy.json').write_text(json.dumps(policy))
        cmd = [command if profile else 'bin/apodexis', 'run', 'examples/stdlib/sqlite.apx',
               '--input',str(tmp/'input.json'),'--json']
        if enabled:
            cmd.extend(['--capabilities',str(tmp/'policy.json')])
        result = subprocess.run(cmd,capture_output=True,text=True,timeout=12)
        if invalid_policy:
            assert result.returncode>0 and 'alpha' not in result.stdout and 'alpha' not in result.stderr,result
            return
        assert result.returncode==0, (result.stdout[:500],result.stderr[:500])
        return json.loads(result.stdout)['output']

    run(request,profile=False,invalid_policy=True)
    assert run(request,enabled=False)['error']=='capability_denied'
    assert json.loads(run(request)['value'])==[{'id':1,'label':'alpha'}]
    assert json.loads(run({'query':'by_id','params':{'id':2}})['value'])==[{'id':2,'label':'零'}]
    assert json.loads(run({'query':'by_id','params':{'id':55}})['value'])==[]
    for bad in [dict(request,sql='SELECT 1'),dict(request,path=str(db)),dict(request,query='unlisted'),
                dict(request,params={'id':'1'}),dict(request,params={'id':True}),dict(request,params={}),
                dict(request,params={'id':1,'other':2})]:
        assert run(bad)['tag']=='err',bad
    query=policy['sqlite']['queries'][0]
    query['sql']='SELECT id, label FROM sample WHERE id >= :id'
    assert run(request)['error']=='sqlite_row_limit'
    query['sql'] = 'SELECT printf(\'%0100d\', :id) AS label'
    policy['max_bytes'] = 80
    assert run(request)['error'] == 'sqlite_result_limit'
    del policy['max_bytes']
    for sql in ['DELETE FROM sample WHERE id=:id','SELECT :id; SELECT 2', 'SELECT ?']:
        query['sql']=sql
        run(request,invalid_policy=True)
    query['sql']='SELECT :id AS id'
    link=tmp/'link'; link.symlink_to(db);policy['sqlite']['path']=str(link)
    run(request,invalid_policy=True)
    assert hashlib.sha256(db.read_bytes()).hexdigest()==before
    print('SQLite: real CLI, bound queries, typed parameters, row bounds, denied writes and unchanged database PASS')
