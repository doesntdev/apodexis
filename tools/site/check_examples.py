"""Exercise every guide module with a local native compiler (APX or bin/apodexis)."""
from pathlib import Path
import json
import os
import re
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
APX = Path(os.environ.get('APX', ROOT / 'bin/apodexis')).resolve()


def command(*args):
    proc = subprocess.run([APX, *args, '--json'], text=True, capture_output=True, timeout=15)
    if proc.returncode:
        raise SystemExit(f'{args}: {proc.stderr} {proc.stdout[-1300:]}')
    result = json.loads(proc.stdout)
    assert result['status'] == 'ok', result
    return result


def check(path):
    tests = command('verify', path)['test']['tests']
    assert tests and all(t['status'] == 'ok' for t in tests), (path, tests)
    print(path.name, len(tests), 'passed')


with tempfile.TemporaryDirectory() as tmp:
    base = Path(tmp)
    for x in json.loads((HERE / 'examples.json').read_text()):
        path = base / (x['name'] + '.apx')
        path.write_text(x['source'])
        check(path)
        data = base / 'input.json'
        data.write_text(json.dumps(x['input']))
        assert command('run', path, '--input', data)['output'] == x['expected']
    for source in re.findall(r'^```apx\n(.*?)^```', (HERE / 'guide.md').read_text(), re.M | re.S):
        path = base / (source.split()[1] + '.apx')
        path.write_text(source)
        check(path)
