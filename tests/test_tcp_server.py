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

    def test_asset_snapshot(self):
        self.src.write_text('M assets\nF main args:[str]->i64\n  C (asset_read args[0])\n    err why\n      R (cli_print why)\n    ok data\n      R (cli_write data)\nX ungranted\n  A (= (asset_read "file.bin") (err "capability_denied"))\n')
        self.build('--server')
        root = self.folder/'public'
        (root/'data').mkdir(parents=True)
        file = root/'data/file.bin'
        blob = bytes(range(256))*2048
        file.write_bytes(blob)
        def read(name, grant=True):
            options = ['--asset-root',str(root)] if grant else []
            p = self.start(*options,'--',name)
            with self.connect() as client:
                got = receive(client)
            self.stop(p)
            return got
        self.assertEqual(read('data/file.bin',False),b'capability_denied')
        p=self.start('--asset-root',str(root),'--','data/file.bin')
        file.write_bytes(b'changed after launch')
        with self.connect() as client:
            self.assertTrue(receive(client)==blob)
        self.stop(p)
        self.assertEqual(read('data/file.bin'),b'changed after launch')
        for key in ['file.bin','/data/file.bin','../echo.apx','data/../echo.apx','data//file.bin']:
            self.assertEqual(read(key),b'asset_not_found')
        result=sp.run([APX,'test',self.src,'--json'],capture_output=True,timeout=8)
        self.assertEqual(result.returncode,0,result.stdout[:300])
        cli=self.folder/'cli'
        sp.run([APX,'build',self.src,'--cli','-o',cli],capture_output=True,check=True,timeout=8)
        self.assertEqual(sp.check_output([cli,'data/file.bin'],cwd=root),b'capability_denied')

    def test_unsafe_assets_fail_before_bind(self):
        self.build('--server')
        root=self.folder/'public'
        root.mkdir()
        def refused(folder,*extra):
            r=sp.run([self.exe,'--bind',LOOP,'--port','0','--asset-root',folder,*extra],
                     capture_output=True, timeout=3)
            self.assertEqual((r.returncode,r.stdout),(64,b''))
        alias=self.folder/'alias'
        alias.symlink_to(root, target_is_directory=True)
        refused(alias)
        refused(root,'--asset-root',root)
        refused(self.folder/'missing')
        for op in ('symlink','hardlink','fifo','hidden','oversize','symlink_dir'):
            with self.subTest(op=op):
                node=root/('.hidden' if op=='hidden' else 'file')
                if op=='symlink':node.symlink_to(self.src)
                if op=='hardlink':os.link(self.src,node)
                if op=='fifo':os.mkfifo(node)
                if op=='hidden':node.write_text('private')
                if op=='oversize':node.write_bytes(b'x'*524289)
                if op=='symlink_dir':node.symlink_to(self.folder,target_is_directory=True)
                refused(root)
                node.unlink()
        nested=root
        for _ in range(8):
            nested=nested/'nested'
            nested.mkdir()
        self.stop(self.start('--asset-root', root))
        (nested/'too_deep').mkdir()
        refused(root)
        (nested/'too_deep').rmdir()
        while nested!=root:
            nested.rmdir()
            nested=nested.parent
        for i in range(16): (root/str(i)).write_bytes(b'x'*524288)
        self.stop(self.start('--asset-root', root))
        (root/'extra').write_bytes(b'x')
        refused(root)
        (root/'extra').unlink()
        for i in range(257): (root/str(i)).touch()
        refused(root)

    def children(self, p):
        return set(map(int,Path(f'/proc/{p.pid}/task/{p.pid}/children').read_text().split()))

    def test_ready_isolated_pool_single_use(self):
        self.build('--server')
        p=self.start('--workers','2')
        before=self.children(p)
        self.assertEqual(len(before),2,'no warm workers at readiness')
        for pid in before:
            status=Path(f'/proc/{pid}/status').read_text()
            self.assertIn('Seccomp:\t2',status)
            self.assertIn('NoNewPrivs:\t1',status)
            self.assertEqual({f.name for f in Path(f'/proc/{pid}/fd').iterdir()},{'2','3'})
        with self.connect() as a, self.connect() as b:
            a.sendall(b'A'); b.sendall(b'B')
            self.assertEqual((a.recv(1),b.recv(1)),(b'A',b'B'))
            self.assertTrue(before <= self.children(p))
            for pid in before:
                self.assertEqual({f.name for f in Path(f'/proc/{pid}/fd').iterdir()},{'0','1','2'})
            a.shutdown(socket.SHUT_WR);b.shutdown(socket.SHUT_WR)
            self.assertEqual((receive(a),receive(b)),(b'',b''))
        self.assertTrue(before.isdisjoint(self.children(p)))
        self.assertEqual(self.echo(b'fresh'),b'fresh')
        self.stop(p)
        for pid in before:self.assertFalse(Path(f'/proc/{pid}').exists())

    def test_warm_worker_death_and_parent_cleanup(self):
        self.build('--server')
        p=self.start('--workers','1')
        before=self.children(p)
        self.assertEqual(len(before),1)
        pidfd=os.pidfd_open(next(iter(before)))
        try:
            import signal
            signal.pidfd_send_signal(pidfd,signal.SIGKILL)
            self.assertTrue(select.select([pidfd],[],[],2)[0])
        finally:
            os.close(pidfd)
        self.assertEqual(self.echo(b'fresh'),b'fresh')
        children=self.children(p)
        self.stop(p)
        for pid in children:self.assertFalse(Path(f'/proc/{pid}').exists())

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

    def test_event_admission_and_parked_readers(self):
        from contextlib import ExitStack
        self.build('--server')
        p=self.start('--workers','2','--connections','96','--timeout-ms','4000')
        with ExitStack() as stack:
            empty=[stack.enter_context(self.connect()) for _ in range(40)]
            held=[stack.enter_context(self.connect()) for _ in range(36)]
            for i,c in enumerate(held):
                c.settimeout(1);c.sendall(bytes([i]));self.assertEqual(c.recv(1),bytes([i]))
            self.assertEqual(self.echo(b'new'),b'new')
            self.assertLessEqual(len(self.children(p)),96)
            for i,c in enumerate(reversed(held)):
                c.sendall(bytes([i+100]));c.shutdown(socket.SHUT_WR)
                self.assertEqual(receive(c),bytes([i+100]))
            for c in empty:
                c.sendall(b'later');c.shutdown(socket.SHUT_WR)
                self.assertEqual(receive(c),b'later')
            self.assertEqual(self.echo(b'fresh'),b'fresh')
        all_pids=self.children(p);self.stop(p)
        self.assertTrue(all(not Path(f'/proc/{pid}').exists() for pid in all_pids))

    def test_event_deadlines_and_grants(self):
        self.build('--server')
        valid=[self.exe,'--bind',LOOP,'--port','0','--workers','2','--connections']
        for opts in [['0'],['1'],['257'],['8','--connections','9']]:
            r=sp.run(valid+opts,capture_output=True,timeout=3)
            self.assertEqual((r.returncode,r.stdout),(64,b''))
        self.start('--workers','2','--connections','8','--timeout-ms','450','--max-output-bytes','4')
        with self.connect() as empty, self.connect() as held:
            held.sendall(b'XX');self.assertEqual(held.recv(2),b'XX')
            self.assertEqual(self.echo(b'1234'),b'1234')
            held.sendall(b'YYY');self.assertEqual(receive(held),b'')
            self.assertTrue(select.select([empty],[],[],1.5)[0]);self.assertEqual(empty.recv(1),b'')
        self.assertEqual(self.echo(b'good'),b'good')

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
