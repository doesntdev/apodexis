"""Real CLI and standalone execution; no external packages, MCP client or installation."""
import json
import os
from pathlib import Path
import resource
import subprocess as sp
import tempfile
import time
import unittest

MIB = 1024 * 1024
APX = Path(os.environ.get('APX_TEST_COMPILER', 'bin/apodexis')).resolve()


class LocalRun(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory(dir='.build')
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name).resolve()
        self.src = self.root / 'work.apx'
        self.exe = self.root / 'work'
        self.data = self.root / 'input.json'

    def program(self, source):
        self.src.write_text('M budget\n' + source + '\n', encoding='utf-8')
        sp.run([APX, 'build', self.src, '-o', self.exe], check=True, capture_output=True, timeout=20)

    def call(self, standalone, payload, *flags, code=None):
        if standalone:
            argv = [self.exe, *flags]
        else:
            self.data.write_bytes(payload)
            argv = [APX, 'run', self.src, '--input', self.data, '--json', *flags]
        proc = sp.run(argv, input=payload if standalone else b'', capture_output=True, timeout=45)
        self.assertEqual(proc.returncode, 2 if code else 0, (proc.stderr[:180],proc.stdout[:230]))
        reply = json.loads(proc.stdout)
        if code:
            self.assertEqual(reply['diagnostic']['code'], code)
            self.assertNotIn('output', reply)
        else:
            self.assertEqual(reply['status'], 'ok')
        return reply

    def test_input_and_result_beyond_file_and_frame_caps(self):
        self.program('F main payload:str->str\n  R payload')
        data = 'a' * (33 * MIB) + '\0æ'
        wire = json.dumps(data, ensure_ascii=False).encode()
        for standalone in (False, True):
            with self.subTest(standalone=standalone):
                result = self.call(standalone, wire, '--max-input-bytes', str(len(wire)),
                                   '--max-output-bytes', str(len(wire)))
                self.assertEqual(len(result['output']), len(data))
                self.assertTrue(result['output'] == data)

    def test_implicit_bytes_and_actual_encoded_length(self):
        self.program('F main a:str->str\n  R (cat a a)')
        for standalone in (False, True):
            with self.subTest(standalone=standalone):
                arg = b'"'+b'x'*(9*MIB)+b'"'
                self.assertTrue(self.call(standalone, arg)['output'] == 'x'*(18*MIB))
                self.call(standalone, arg, '--max-input-bytes', '60', code='R202')
                self.call(standalone, arg, '--max-output-bytes', '60', code='R203')
                # Byte flags apply to normalized JSON, not the wire whitespace or escaped source.
                self.assertEqual(self.call(standalone, b'  "\\u0061" ', '--max-input-bytes', '3',
                                           '--max-output-bytes', '4')['output'], 'aa')
                self.call(standalone, b'"a"', '--max-input-bytes', '2', code='R202')
                self.call(standalone, b'"a"', '--max-output-bytes', '3', code='R203')
                self.call(standalone, b'"a"', '--fuel', '0', code='R201')

    def test_memory_and_address_space(self):
        # A single large buffer and its owned result need more than the former
        # payload, backing and address space ceilings. Return only its length.
        self.program('F main n:i64->i64\n  R (# (str_repeat "abcdefghijklmnop" n))')
        n = 264 * MIB
        for standalone in (False, True):
            with self.subTest(standalone=standalone):
                reply = self.call(standalone, str(n//16).encode())
                self.assertEqual(reply['output'], n)
                self.assertGreater(reply['fuel_used'], 1000000)

    def test_inherited_limits(self):
        self.program('F main->i64\n  R 3')
        # Reading stdin keeps the real executable alive while the parent inspects it.
        with sp.Popen([self.exe], stdin=sp.PIPE, stdout=sp.PIPE) as proc:
            try:
                stop = time.monotonic()+8
                while Path(f'/proc/{proc.pid}/syscall').read_text().split()[0] != '0':
                    if time.monotonic()>stop:
                        self.fail('child never blocked in read')
                    time.sleep(.01)
                for which in (resource.RLIMIT_AS,resource.RLIMIT_CPU,resource.RLIMIT_FSIZE,resource.RLIMIT_STACK):
                    with self.subTest(which=which):
                        self.assertEqual(resource.prlimit(proc.pid,which),resource.getrlimit(which))
            finally:
                proc.communicate(b'null',timeout=5)
            self.assertEqual(proc.returncode,0)

    def test_no_implicit_fuel_cutoff_and_explicit_opt_in(self):
        self.program('F main n:i64->i64\n  L i 0\n  W (< i n)\n    S i (+ i 1)\n  R i')
        for standalone in (False,True):
            with self.subTest(standalone=standalone):
                result=self.call(standalone,b'500000')
                self.assertEqual(result['output'],500000)
                self.assertGreater(result['fuel_used'],1000000)
                self.call(standalone,b'500000','--fuel','1000000',code='R201')

    def test_internal_json_is_not_a_transport_frame(self):
        self.program('F main n:i64->result i64 str\n'
                     '  L s (str_repeat " " n)\n'
                     '  R (json_decode i64 (cat s "42"))')
        arg = str(9*MIB).encode()
        for standalone in (False, True):
            with self.subTest(standalone=standalone):
                self.assertEqual(self.call(standalone, arg)['output'], {'tag': 'ok', 'value': 42})
                self.call(standalone, arg, '--bounded', code='R202')

    def test_large_encoded_string(self):
        self.program('F main n:i64->i64\n  R (# (json_encode (str_repeat "q" n)))')
        for standalone in (False, True):
            with self.subTest(standalone=standalone):
                self.assertEqual(self.call(standalone, str(9*MIB).encode())['output'], 9*MIB+2)
                self.call(standalone, str(9*MIB).encode(), '--bounded', code='R203')

    def test_mcp_limits_remain_external_to_language(self):
        def request(i, method, params):
            return json.dumps(dict(jsonrpc='2.0', id=i, method=method, params=params))+'\n'
        wire = request(1, 'initialize', {'protocolVersion':'2025-11-25','capabilities':{},
                                         'clientInfo':{'name':'limits','version':'1'}})
        wire += '{"jsonrpc":"2.0","method":"notifications/initialized"}\n'
        for i,n in enumerate((9*MIB, 17), start=2):
            args = {'source':'M budget\nF main n:i64->i64\n  R (# (json_encode (str_repeat "q" n)))\n',
                    'input':n, 'limits':{'fuel':1000000,'max_input_bytes':None,'max_output_bytes':None}}
            wire += request(i,'tools/call',{'name':'apodexis_run','arguments':args})
        result=sp.run([APX,'mcp'],input=wire.encode(),capture_output=True,timeout=30,check=True)
        replies={r['id']:r['result'] for r in map(json.loads,result.stdout.splitlines())}
        self.assertEqual(replies[2]['structuredContent']['diagnostic']['code'],'R203')
        self.assertEqual(replies[3]['structuredContent']['output'],19)

    def test_embedded_nul_cannot_truncate_input(self):
        self.program('F main->i64\n  R 7')
        self.data.write_bytes(b'null\0false')
        proc = sp.run([APX, 'run', self.src, '--input', self.data],capture_output=True,timeout=10)
        self.assertEqual(proc.returncode, 66)
        self.call(True,b'null\0false',code='A103')

    def test_default_remains_local_even_with_an_explicit_policy(self):
        self.program('F main n:i64->result i64 str\n'
                     '  L i 0\n  W (< i n)\n    S i (+ i 1)\n'
                     '  R (fs_write "answer" (str_i64 i))')
        policy = self.root / 'grants.json'
        policy.write_text(json.dumps({'schema':'apodexis.host_policy.v1','write_root':str(self.root)}))
        result = self.call(False, b'500000', '--capabilities', policy)
        self.assertEqual(result['output'], {'tag':'ok', 'value':6})
        self.assertEqual((self.root/'answer').read_bytes(), b'500000')

    def test_explicit_limits_and_output_errors(self):
        self.program('F main x:str->str\n  R x')
        self.data.write_bytes(b'"abc"')
        for argv in ([APX,'run',self.src,'--input',self.data], [self.exe]):
            with self.subTest(argv=argv):
                with open('/dev/full', 'wb', buffering=0) as dest:
                    proc = sp.run(argv,input=b'"abc"',stdout=dest,stderr=sp.PIPE,timeout=10)
                self.assertNotEqual(proc.returncode,0)
                # A standalone executable should accept flags in any order.
                proc = sp.run([*argv, '--fuel','3','--bounded','--max-input-bytes','4'],
                              input=b'"abc"',capture_output=True,timeout=10)
                self.assertEqual(proc.returncode,2)
                self.assertEqual(json.loads(proc.stdout)['diagnostic']['code'], 'R202')

    def test_authority_unchanged(self):
        self.program('F main->result str str\n  R (fs_read "sample")')
        for standalone in (False,True):
            self.assertEqual(self.call(standalone,b'null')['output'],{'tag':'err','error':'capability_denied'})


if __name__ == '__main__':
    unittest.main(verbosity=2)
