"""Independent oracles for the public stdio tools, including binary containers."""
import argparse
import base64
import decimal
import gzip
import hashlib
import io
import json
from pathlib import Path
import random
import tempfile
import zipfile

from test_stdlib_integration import session


def check(client):
    limits = dict(fuel=1_000_000, max_input_bytes=1_000_000, max_output_bytes=1_000_000)
    cache = {}

    def execute(expr, target, data, arg='[i64]', trap=False):
        source = 'M interop\nF main a:' + arg + '->' + target + '\n  R ' + expr + '\n'
        if source not in cache:
            if len(cache) == 6:
                for key in cache.values():
                    client.call('release', artifact_id=key)
                cache.clear()
            cache[source] = client.call('compile', source=source)['artifact_id']
        reply = client.rpc('tools/call', dict(name='apodexis_invoke',arguments=dict(
            artifact_id=cache[source], input=data, limits=limits)))
        result = reply['structuredContent']
        if trap:
            assert reply['isError'] and result['status']=='error' and result['diagnostic']['phase']=='runtime', result
            return
        assert result['status']=='ok' and not reply['isError'], str(result)[:300]
        return result['output']

    def binary(expr, data, reject=False):
        v = execute(expr, 'result [i64] str', list(data))
        if reject:
            assert v['tag']=='err', str(v)[:120]
            return
        assert v['tag']=='ok', v
        return bytes(v['value'])

    rng = random.Random(112233)
    for size in [0, 1, 2, 3, 91, 997, 4096]:
        data = rng.randbytes(size)
        assert execute('(sha256 a)', 'str', list(data)) == hashlib.sha256(data).hexdigest()
        assert execute('(base64_encode a)', 'result str str', list(data))['value'] == base64.b64encode(data).decode()
        assert execute('(hex_encode a)', 'result str str', list(data))['value'] == data.hex()
    print('binary: Python SHA-256, Base64, hex vectors PASS')
    name = 'data/é.bin'
    payloads = [b'', b'x', bytes(range(256)), rng.randbytes(2048), b'records,groups,32,120\r\n'*240,
                bytes(rng.choices(range(10), k=5000))]
    for data in payloads:
        packed = binary('(archive_gzip_encode a)', data)
        assert gzip.decompress(packed)==data
        assert binary('(archive_gzip_decode a)',packed)==data
        if data.startswith(b'records,'):
            assert len(packed)<len(data)
        for level in [0, 1, 9]:
            wire = gzip.compress(data, compresslevel=level, mtime=0)
            assert binary('(archive_gzip_decode a)',wire)==data
        binary('(archive_gzip_decode a)',packed[:-1],True)
        bad = bytearray(packed); bad[-8] ^= 1
        binary('(archive_gzip_decode a)',bad,True)
        wire = binary('(archive_zip_create a "data/é.bin")',data)
        with zipfile.ZipFile(io.BytesIO(wire)) as z:
            assert z.namelist()==[name] and z.read(name)==data
            if data.startswith(b'records,'):
                assert z.getinfo(name).compress_type==zipfile.ZIP_DEFLATED
        for method in [zipfile.ZIP_DEFLATED,zipfile.ZIP_STORED]:
            handle=io.BytesIO()
            with zipfile.ZipFile(handle,'w',method) as z:
                z.writestr('first',b'prefix');z.writestr(name,data)
            zipped=handle.getvalue()
            assert execute('(archive_zip_list a)','result [str] str',list(zipped))['value']==['first',name]
            assert binary('(archive_zip_get a "data/é.bin")',zipped)==data
            binary('(archive_zip_get a "data/é.bin")',zipped[:-3],True)
    print('archives: independent gzip and single/multiple-entry ZIP interoperability, CRC and size rejection PASS')
    for op in ['decimal_add','decimal_sub','decimal_mul','decimal_div']:
        ctx=decimal.Context(prec=60,rounding=decimal.ROUND_DOWN)
        with decimal.localcontext(ctx):
            for _ in range(24):
                a=decimal.Decimal(rng.randint(-10**10,10**10))/100
                b=decimal.Decimal(rng.randint(1,10**10))/100
                want={'decimal_add':a+b,'decimal_sub':a-b,'decimal_mul':a*b,'decimal_div':a/b}[op]
                if abs(want)>decimal.Decimal('90000000000000000'):
                    continue
                got=execute('('+op+' a[0] a[1] 2)','str',[str(a),str(b)],'[str]')
                assert got==str(want.quantize(decimal.Decimal('0.01'))),(a,b,want,got)
    for expr,arg in [('(decimal_div "1" a 2)','0'),('(decimal_pow a 18 2)','999999999'),
                     ('(decimal_sqrt a 2 2)','-1'),('(decimal_total [a] 12)','1'),
                     ('(decimal_add a "1" 0)','9223372036854775807'),('(decimal_abs a 0)','-9223372036854775808')]:
        execute(expr,'str',arg,'str',True)
    assert execute('(decimal_stddev a 2 2)','str',['0.01','0.02'],'[str]')=='0.00'
    assert execute('(decimal_stddev a 2 1)','str',['0.01','0.02'],'[str]')=='0.01'
    print('decimal: independent fixed-scale arithmetic, ties and native traps PASS')
    assert execute('(json_pointer a "/a~1b/0/~0key")','result str str',json.dumps({'a/b':[{'~key':7}]}),'str')['value']=='7'
    assert execute('(yaml_valid a)','bool','s: "unterminated','str') is False
    assert execute('(xml_valid a)','bool','<a x="1"y="2"/>','str') is False
    assert execute('(regex_search "[0-9]+" a)','result i64 str','é42','str')['value']==2
    print('formats and UTF-8 regex byte offset PASS')


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--app',type=Path,default=Path.cwd())
    args=parser.parse_args()
    with tempfile.TemporaryDirectory(dir=Path('.build').resolve()) as root:
        with session(args.app.resolve()/'bin/apx-mcp',root) as client:
            check(client)
