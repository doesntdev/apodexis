"""Optional large-file integration: only the APX program reads or counts the file."""
import json
from pathlib import Path
import subprocess
import tempfile

with tempfile.TemporaryDirectory(dir='.build') as root:
    root=Path(root).resolve(); data=root/'data'; data.mkdir(mode=0o700)
    p=data/'data.txt'; line=('abcd'*21+'é☺\r\n').encode(); rows=100_000
    with p.open('wb') as f:
        for _ in range(rows):f.write(line)
        f.write(b'end')
    assert p.stat().st_size>8*1024*1024
    page_size=65536
    policy=root/'policy.json'; policy.write_text(json.dumps(dict(schema='apodexis.host_policy.v4',chunk_root=str(data),max_bytes=page_size,max_requests=1)))
    req=root/'cursor.json';cursor=dict(request=dict(path=p.name,offset=0,bytes=page_size),carry='',lines=0)
    for i in range(1,200):
        req.write_text(json.dumps(cursor))
        response=subprocess.run(['bin/apodexis','run','examples/stdlib/stream_count.apx','--input',str(req),'--capabilities',str(policy),'--json','--fuel','1000000'],text=True,capture_output=True,timeout=12)
        assert not response.returncode,(i,response.stdout[:350],response.stderr[:350]);value=json.loads(response.stdout)['output'];assert value['tag']=='ok',value
        page=value['value'];delta=page['offset']-cursor['request']['offset'];assert 0<=delta<=page_size
        if page['done']:
            assert page['offset']==p.stat().st_size and page['lines']==rows+1 and page['carry']=='' and delta==0,page
            print('native streaming:',page['offset'],'bytes;',page['lines'],'lines;',i,'bounded requests PASS');break
        assert delta and len(page['carry'].encode())<=len(line)
        cursor['request']['offset']=page['offset'];cursor['carry']=page['carry'];cursor['lines']=page['lines']
    else: raise AssertionError('stream did not reach EOF')
