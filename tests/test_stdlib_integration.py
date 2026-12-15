"""Optional real-process acceptance; the compiler and default tests are Python-free."""
import argparse
import contextlib
import gzip
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

LIMITS = dict(fuel=1_000_000, max_input_bytes=65536, max_output_bytes=131072)


class Client:
    def __init__(self, command, library):
        self.p = subprocess.Popen([command, '--library', library], stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, text=True, encoding='utf-8')
        self.seq = 0

    def rpc(self, method, params):
        self.seq += 1
        print(json.dumps(dict(jsonrpc='2.0', id=self.seq, method=method, params=params)),
              file=self.p.stdin, flush=True)
        reply = json.loads(self.p.stdout.readline())
        assert reply.get('id') == self.seq and 'result' in reply, reply
        return reply['result']

    def call(self, tool, **args):
        raw = self.rpc('tools/call', dict(name='apodexis_' + tool, arguments=args))
        result = raw['structuredContent']
        assert result == json.loads(raw['content'][0]['text'])
        assert not raw['isError'] and result['status'] == 'ok', (tool, str(result)[:900])
        return result

    def run(self, name, version, data):
        result = self.call('invoke_saved', name=name, version=version, input=data, limits=LIMITS)
        assert result['execution']['status'] == 'ok'
        return result['execution']['output']


@contextlib.contextmanager
def session(command, library):
    client = Client(command, library)
    try:
        client.rpc('initialize', {})
        print('{"jsonrpc":"2.0","method":"notifications/initialized"}', file=client.p.stdin, flush=True)
        yield client
    finally:
        client.p.stdin.close()
        if client.p.wait(timeout=20):
            raise RuntimeError('authoring server exited with an error')
        client.p.stdout.close()


def exercise(app, old_binary, directory):
    binary = app / 'bin/apx-mcp'
    legacy = 'M old\nF sum n:i64->i64\n  R (+ n 1)\nF main n:i64->i64\n  R (sum n)\nX check\n  A (= (main 4) 5)\n'
    with session(old_binary or binary, directory) as old:
        original = old.call('save', name='legacy', mutation_id='legacy', source=legacy,
                            description='Confirm preexisting callable precedence')
        assert old.run('legacy', 1, 4) == 5
    with session(binary, directory) as client:
        assert client.run('legacy', 1, 4) == 5
        assert client.call('inspect', name='legacy')['tool'] == original['tool']
        listing = client.rpc('tools/list', {})['tools']
        assert len(listing) == 28
        caps = client.call('capabilities')
        assert caps['library']['permissions'] == 'denied'
        assert set(caps['mcp_tools']) == {t['name'] for t in listing}
        catalog = client.rpc('resources/read', dict(uri='apodexis://spec/opcodes'))['contents'][0]
        ops = json.loads(catalog['text'])
        guide = client.rpc('resources/read', dict(uri='apodexis://spec/stdlib'))['contents'][0]['text']
        assert guide == (app/'resources/stdlib.md').read_text()
        assert ops == json.loads((app/'resources/schemas/mcp-agent-catalog.v1.json').read_text())['builtins']
        assert len(set(op['name'] for op in ops)) == len(ops)
        for op in ops:
            code = op.get('opcode', 0)
            if 58 <= code < 1000 or code >= 1010:
                assert '`' + op['name'] + '`' in guide, op
        programs = sorted((app/'examples/stdlib').glob('*.apx'))
        required = {'collections', 'rowdiff_indexed', 'table', 'read_chunks', 'typed_csv', 'csv',
                    'dates', 'text', 'math', 'spatial', 'wire', 'binary', 'formats', 'sqlite', 'archive', 'stream', 'stream_count'}
        assert required <= {p.stem for p in programs}
        total = 0
        for p in programs:
            source = p.read_text()
            verdict = client.call('verify', source=source)
            tests = verdict['test']['tests']
            assert len(tests) > 0 and all(x['status'] == 'ok' for x in tests), p.name
            receipt = client.call('save', name=p.stem, mutation_id='create_'+p.stem,
                                  description='Example '+p.stem, source=source)
            assert receipt['tool']['test_count'] == len(tests)
            assert receipt['tool']['source_text_hash'] == 'apxs1:' + hashlib.sha256(source.encode()).hexdigest()
            assert client.call('inspect', name=p.stem, version=1)['source'] == source
            total += len(tests)
        target = dict(name='collections', version=1, symbol='active')
        impact = client.call('impact', **target)
        assert impact['entrypoint_affected'] and 'stable_ties' in impact['affected_tests']
        edit = client.call('edit', name='collections', expected_version=1,
                           changes=[dict(op='rename', symbol='active', new_name='eligible')])
        args = dict(name='collections', expected_version=1, edit_id=edit['edit_id'])
        preview = client.call('preview', **args)
        assert '(filter rows eligible)' in preview['added'] and 'row.active' in preview['added']
        assert not preview['contract_changed']
        receipt = client.call('commit_edit', **args, mutation_id='rename')
        assert receipt['tool']['version'] == 2
        print('MCP:',len(ops),'catalog entries;',len(programs),'verified saved programs;',total,'source tests')
    with session(binary, directory) as client:
        row = dict(id='a', team='blue', score=4, active=True)
        for v in [1,2]:
            assert client.run('collections',v,[row]) == {'blue':[row]}
        assert client.run('table',1,[['ratio','key','amount','enabled'],['0.5','x','-2','true']]) == {
            'tag':'ok','value':[dict(ratio=0.5,key='x',amount=-2,enabled=True)]}
        def checked(name, data):
            result = client.run(name, 1, data)
            assert result['tag'] == 'ok', (name, result)
            return result['value']

        assert checked('rowdiff_indexed', dict(before=[], after=[dict(id='x', hash='1')])) == {
            'added': ['x'], 'removed': [], 'changed': []}
        assert checked('csv', 'score,name,other\n9,Ada,ignored') == 'name,score\nAda,9'
        assert checked('typed_csv', 'units,id,price,active\n2,a,0.5,true\n7,b,1,false') == [
            dict(id='a', units=2, price=0.5, active=True)]
        assert checked('dates', '1970-01-01T00:30:00+01:00') == '1969-12-31T23:30:00Z'
        assert client.run('text', 1, None) == 'hello world: alpha, beta'
        assert client.run('math', 1, ['-1.50', '3.01']) == '1.51'
        assert client.run('spatial', 1, 0.0) == [1.0, 0.0, 0.0]
        assert client.run('wire', 1, [1.0]) == [0, 0, 128, 63]
        assert checked('binary', [97, 0, 98]) == 'YQBi'
        assert json.loads(checked('formats', '<r><a>1</a></r>'))['children'][0]['text'] == '1'
        assert checked('archive', list(gzip.compress(b'abc', mtime=0))) == [97, 98, 99]
        assert checked('stream', 'a\r\nb') == ['', 'a', 'b']
        denied = {'tag': 'err', 'error': 'capability_denied'}
        req = dict(path='x', offset=0, bytes=4)
        assert client.run('read_chunks', 1, req) == denied
        assert client.run('stream_count', 1, dict(request=req, carry='', lines=0)) == denied
        assert client.run('sqlite', 1, '{}') == denied
        print('MCP: source compatibility, every example after restart, static rename and denied effects PASS')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--app', type=Path, default=Path('.'))
    parser.add_argument('--previous', type=Path)
    opts = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix='stdlib-mcp-',dir='.build') as root:
        exercise(opts.app.resolve(), opts.previous, Path(root).resolve())
