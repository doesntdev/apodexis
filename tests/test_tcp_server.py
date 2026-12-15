"""Exercise the installed CLI and generated native TCP profile, not a mock transport."""
import json
import os
from pathlib import Path
import select
import socket
import subprocess as sp
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
APX = Path(os.environ.get('APX_TEST_COMPILER', ROOT/'bin/apodexis')).resolve()
LOOP = '127.0.0.1'


def receive(client):
    data = bytearray()
    try:
        while block := client.recv(32768):
            data.extend(block)
    except ConnectionResetError:
        pass
    return bytes(data)


class Listener(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(dir=ROOT/'.build')
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        self.src = self.folder/'echo.apx'
        self.src.write_bytes((ROOT/'examples/filecopy.apx').read_bytes())
        self.exe = self.folder/'echo'

    def build(self, *flags, status=0):
        p = sp.run([APX, 'build', self.src, *flags, '-o', self.exe], capture_output=True, timeout=15)
        self.assertEqual(p.returncode, status, p.stderr + p.stdout[:350])
        self.assertEqual(self.exe.is_file(), status == 0)
        if not status:
            return json.loads(p.stdout)

    def start(self, *options, port=0):
        p = sp.Popen([self.exe, '--bind', LOOP, '--port', str(port), *options], cwd=self.folder,
                     stdin=sp.DEVNULL, stdout=sp.PIPE, stderr=sp.PIPE, env={'PATH': '/no-tools'})
        self.addCleanup(self.stop, p)
        self.assertTrue(select.select([p.stdout], [], [], 4)[0], 'no readiness line')
        ready = p.stdout.readline()
        self.assertTrue(ready, 'server exited before readiness')
        msg = json.loads(ready)
        self.assertEqual(msg['address'], LOOP)
        self.assertGreater(msg['port'], 0)
        self.port = msg['port']
        return p

    def stop(self, p):
        if p.poll() is None:
            p.terminate()
            try:
                self.assertEqual(p.wait(timeout=3), 0)
            except sp.TimeoutExpired:
                p.kill()
                p.wait()
                self.fail('shutdown hung')
        if not p.stdout.closed:
            self.assertEqual(p.stdout.read(), b'')
            p.stdout.close()
            p.stderr.close()

    def connect(self):
        return socket.create_connection((LOOP, self.port), timeout=4)

    def echo(self, payload):
        with self.connect() as c:
            c.sendall(payload)
            c.shutdown(socket.SHUT_WR)
            return receive(c)

    def test_binary_stream_before_eof_and_concurrent_clients(self):
        self.assertEqual(self.build('--server')['profile'], 'tcp-v1')
        self.start('--workers', '2')
        with self.connect() as c:
            c.sendall(b'\xff\x00')
            self.assertEqual(c.recv(2, socket.MSG_WAITALL), b'\xff\x00')
            data = bytes(range(256)) * 500
            self.assertEqual(self.echo(data), data)
            c.sendall(b'resume')
            c.shutdown(socket.SHUT_WR)
            self.assertEqual(receive(c), b'resume')

    def test_explicit_launch_grant(self):
        self.build('--server')
        valid = ['--bind', LOOP, '--port', '0']
        for args in [[], ['--port','0'], ['--bind',LOOP], ['--bind','0.0.0.0','--port','0'],
                     ['--bind','localhost','--port','0'], [*valid,'--port','10000'],
                     [*valid,'--output','out'], [*valid,'--workers','33'], [*valid,'--workers','-1'],
                     [*valid,'--timeout-ms','0'], [*valid,'--timeout-ms','30001'],
                     [*valid,'--max-input-bytes','8388609'], [*valid,'--max-output-bytes','0'],
                     *[valid[:-1]+[v] for v in ('65536','-2','80','+0','0x1',' 1','0x','')]]:
            with self.subTest(args=args):
                p = sp.run([self.exe,*args], capture_output=True, cwd=self.folder, timeout=3)
                self.assertEqual((p.returncode,p.stdout), (64,b''))
        self.assertFalse((self.folder/'out').exists())
        self.start('--','--help')
        with self.connect() as c:
            self.assertTrue(receive(c).startswith(b'copy:'))

    def test_profiles_are_distinct(self):
        for flags in [('--cli','--server'),('--server','--cli'),('--server','--server')]:
            self.build(*flags, status=64)
        self.src.write_text('M wrong\nF main n:i64->i64\n  R n\n')
        self.build('--server',status=2)
        for verb in ('run','test','verify','emit-qbe'):
            p=sp.run([APX,verb,self.src,'--server'],capture_output=True,timeout=5)
            self.assertEqual(p.returncode,64)
        self.build()
        p=sp.run([self.exe,'--bind',LOOP,'--port','0'],input=b'1',capture_output=True,timeout=3)
        self.assertEqual(p.returncode,64)

    def test_server_build_does_not_accept_ignored_limits_or_file_input(self):
        for flag in ('--input','--fuel','--max-input-bytes','--max-output-bytes'):
            with self.subTest(flag=flag):
                self.build(flag,'1','--server',status=64)

    def test_busy_port_stop_reap_and_rebind(self):
        self.build('--server')
        p = self.start('--workers','1')
        port = self.port
        busy = sp.run([self.exe,'--port',str(port),'--bind',LOOP],capture_output=True,timeout=3)
        self.assertNotEqual(busy.returncode,0)
        self.assertFalse(busy.stdout)
        with self.connect() as c:
            c.sendall(b'x')
            self.assertEqual(c.recv(1),b'x')
            children = Path(f'/proc/{p.pid}/task/{p.pid}/children').read_text().split()
            self.assertEqual(len(children),1)
            status=Path(f'/proc/{children[0]}/status').read_text()
            self.assertIn('Seccomp:\t2',status)
            fds={f.name for f in Path(f'/proc/{children[0]}/fd').iterdir()}
            self.assertEqual(fds,{'0','1','2'})
            self.stop(p)
            self.assertEqual(receive(c),b'')
            self.assertFalse(Path(f'/proc/{children[0]}').exists())
        self.start(port=port)
        self.assertEqual(self.echo(b'ok'),b'ok')

    def test_timeout_releases_only_slot(self):
        self.build('--server')
        self.start('--workers','1','--timeout-ms','600')
        with self.connect() as slow, self.connect() as queued:
            slow.sendall(b'hold')
            self.assertEqual(slow.recv(4,socket.MSG_WAITALL),b'hold')
            queued.sendall(b'next')
            self.assertFalse(select.select([queued],[],[],0.1)[0])
            self.assertEqual(receive(slow),b'')
            queued.shutdown(socket.SHUT_WR)
            self.assertEqual(receive(queued),b'next')

    def test_completed_response_is_not_reset_by_unread_input(self):
        self.src.write_text('M prefix\nF main args:[str]->i64\n  L first (cli_read 1)\n  R (cli_print "complete")\n')
        self.build('--server')
        self.start()
        with self.connect() as c:
            c.sendall(b'X'*16384)
            self.assertEqual(c.recv(8,socket.MSG_WAITALL),b'complete')
            self.assertEqual(c.recv(1),b'')

    def test_per_connection_budgets(self):
        self.build('--server')
        p=self.start('--max-input-bytes','3')
        self.assertEqual(self.echo(b'abcdef'),b'abc')
        self.assertEqual(self.echo(b'xyz'),b'xyz')
        self.stop(p)
        self.start('--max-output-bytes','3')
        with self.connect() as c:
            c.sendall(b'abc')
            self.assertEqual(c.recv(3,socket.MSG_WAITALL),b'abc')
            c.sendall(b'd')
            self.assertEqual(receive(c),b'')
        self.assertEqual(self.echo(b'xyz'),b'xyz')

    def test_whole_write_limit_and_no_client_diagnostics(self):
        self.src.write_text('M budget\nF main args:[str]->i64\n  L log (cli_error "hidden")\n  L one (cli_print "x")\n  L two (cli_write (text_to_bytes (str_repeat "a" 9000)))\n  R (cli_print (str_i64 two))\n')
        self.build('--server')
        self.start('--max-output-bytes','9000')
        with self.connect() as c:
            self.assertEqual(receive(c),b'x74')

    def test_no_file_or_broker_authority(self):
        self.src.write_text('M denied\nF main args:[str]->i64\n  C (fs_read "echo.apx")\n    err why\n      R (cli_print why)\n    ok contents\n      R 1\n')
        self.build('--server')
        self.start()
        with self.connect() as c:
            self.assertEqual(receive(c),b'capability_denied')

    def test_failure_isolation(self):
        self.src.write_text('M trap\nF main args:[str]->i64\n  C (cli_read 1)\n    ok data\n      ? (= data [0])\n        Z "private trap"\n      ? (= data [1])\n        W true\n          L sent (cli_print (str_repeat "X" 32768))\n      R (cli_print "ready")\n    err why\n      R 1\n')
        self.build('--server')
        self.start('--workers','1','--timeout-ms','500','--max-output-bytes','8388608')
        self.assertEqual(self.echo(b'\0'),b'')
        with self.connect() as c:
            c.setsockopt(socket.SOL_SOCKET,socket.SO_RCVBUF,4096)
            c.sendall(b'\x01')
            self.assertEqual(c.recv(1),b'X')
            self.assertEqual(self.echo(b'\x02'),b'ready')
        self.assertEqual(self.echo(b'\x03'),b'ready')


if __name__ == '__main__':
    unittest.main()
