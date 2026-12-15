"""Run from repository root. Optionally set APX_APP to a relocated distribution."""
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

from test_stdlib_integration import Client

APP = Path(os.environ.get('APX_APP', '.')).resolve()
RESOURCE = APP / 'resources'
CATALOG = json.loads((RESOURCE / 'schemas/mcp-agent-catalog.v1.json').read_bytes())
OPS = {entry['name'] for entry in CATALOG['builtins']}
TOPICS = 'core index compact'.split()
FAMILIES = 'basic collections text math csv dates binary formats archive stream effects'.split()
WORKFLOWS = 'editing effects modules'.split()
NEW = {f'apodexis://{prefix}/{topic}': RESOURCE / 'agent' / prefix / (topic+'.md')
       for prefix, topics in [('spec', TOPICS), ('stdlib', FAMILIES), ('guide', WORKFLOWS)] for topic in topics}


class Guides(unittest.TestCase):
    def test_coverage(self):
        for path in NEW.values():
            self.assertTrue(path.is_file(), path.name)
        compact=NEW['apodexis://spec/compact'].read_text()
        self.assertLess(len(compact.encode()), 16000)
        names=[]
        for family in FAMILIES:
            s=NEW['apodexis://stdlib/'+family].read_text()
            for line in s.splitlines():
                if ' -> ' in line and line.startswith('('):
                    names.append(line[1:].split(')')[0].split()[0])
        self.assertCountEqual(names,OPS)
        for name in names:
            self.assertRegex(compact,r'(?m)^\('+re.escape(name)+r'(?: |\))')
        self.assertNotIn('sorting builtin, arbitrary',(RESOURCE/'language.md').read_text())

    def test_examples(self):
        blocks=re.findall(r'```apodexis\n(.*?)```', NEW['apodexis://spec/core'].read_text(),re.S)
        self.assertGreaterEqual(len(blocks),2)
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'demo.apx'
            for block in blocks:
                p.write_text(block)
                result=subprocess.run([APP/'bin/apodexis','test',p,'--json'],text=True,capture_output=True,timeout=10)
                self.assertEqual(result.returncode,0,result.stdout[:500])
                self.assertTrue(json.loads(result.stdout)['tests'])


class MCP(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup)
        self.client=Client(APP/'bin/apx-mcp',tmp.name)
        self.addCleanup(self.stop)
        init=self.client.rpc('initialize',{})
        print('{"jsonrpc":"2.0","method":"notifications/initialized"}',file=self.client.p.stdin,flush=True)
        self.instructions=init['instructions']

    def stop(self):
        p=self.client.p
        assert p.stdin and p.stdout
        p.stdin.close();self.assertEqual(p.wait(timeout=10),0);p.stdout.close()

    def invalid(self,method,params):
        with self.assertRaises(AssertionError) as err:
            self.client.rpc(method,params)
        self.assertIn('-32602',str(err.exception))

    def test_resources(self):
        rows=self.client.rpc('resources/list',{})['resources']
        self.assertCountEqual([r['uri'] for r in rows],[r['uri'] for r in CATALOG['resources']])
        for uri,path in NEW.items():
            data,=self.client.rpc('resources/read',{'uri':uri})['contents']
            self.assertEqual(data,dict(uri=uri,mimeType='text/markdown',text=path.read_text()))
        for uri in ['apodexis://spec/core\0x','apodexis://stdlib/../language','apodexis://spec/unknown']:
            self.invalid('resources/read',dict(uri=uri))

    def test_full_reference_remains_default(self):
        tools=self.client.rpc('tools/list',{})['tools']
        verify=next(t for t in tools if t['name']=='apodexis_verify')
        for text in [self.instructions,verify['description']]:
            with self.subTest(text=text[:24]):
                uris=re.findall(r'apodexis://spec/([a-z]+)',text)
                self.assertEqual(uris[:3],['language','types','stdlib'])
                self.assertTrue({'core','index','compact'}<=set(uris[3:]))

    def test_compact_decisions(self):
        def page(uri):
            return self.client.rpc('resources/read',dict(uri='apodexis://'+uri))['contents'][0]['text']
        compact=page('spec/compact')
        # Signatures alone cannot distinguish the four legal modes. Use the
        # published mapping, then check its meaning against the native runtime.
        for guide in [compact,page('spec/stdlib'),page('stdlib/math'),
                      self.client.call('lookup',name='decimal_round')['matches'][0]['detail']]:
            modes=re.findall(r'(\d) (truncate|nearest ties away|nearest ties to even|floor)',guide)
            self.assertEqual(dict(modes),{'0':'truncate','1':'nearest ties away',
                                          '2':'nearest ties to even','3':'floor'})
        expressions=' '.join(f'(decimal_round "{v}" 2 {mode})' for mode in range(4)
                             for v in ('1.025','-1.035'))
        result=self.client.call('run',source=f'M cents\nF main->[str]\n  R [{expressions}]\n',
                                input=None,limits=dict(fuel=10000,max_input_bytes=100,max_output_bytes=4096))
        self.assertEqual(result['output'],['1.02','-1.03','1.03','-1.04','1.02','-1.04','1.02','-1.04'])
        for rule in ['stable ascending','first occurrence','literal field','Unicode scalar',
                     'byte offset','YYYY-MM-DD','clamp','14:00','~0','~1','flat struct',
                     'zero spare bits','xyzw','radians','relative','carry','--cli','77']:
            with self.subTest(rule=rule):self.assertIn(rule.lower(),compact.lower())
        self.assertEqual(len(re.findall(r'^\([^ )]+(?: |\))',compact,re.M)),len(OPS))

    def test_compact_call_names_are_explicit(self):
        for name, canonical in {'trim': 'str_trim', 'split': 'str_split', 'join': 'str_join', 'starts_with': 'str_starts_with', 'ends_with': 'str_ends_with', 'replace': 'str_replace', 'normalize': 'str_normalize', 'lower': 'str_lower_ascii', 'upper': 'str_upper_ascii', 'repeat': 'str_repeat'}.items():
            row, = self.client.call('lookup',name=name)['matches']
            self.assertEqual(row['name'],canonical)
            short = f'M a\nF main s:str->str\n  R ({name} s)\n'
            fmt = self.client.call('format',source=short)['source']
            self.assertIn(f'({canonical} s)',fmt)
        for name in ('find','slice','format','get','opaque_fn'):
            src=f'M a\nF main s:str->bool\n  R ({name} s "[")\n'
            diag=self.client.rpc('tools/call',dict(name='apodexis_check',arguments=dict(source=src)))['structuredContent']['diagnostics'][0]
            self.assertEqual(diag['code'],'N101')
            self.assertNotIn('Suggested:',diag['message'])
            self.assertEqual(self.client.call('lookup',name=name)['matches'],[])
        self.assertEqual(self.client.call('check',source='M helper\nF split s:str->str\n  R s\nF main s:str->str\n  R (split s)\n')['status'],'ok')

    def test_asset_read_cannot_access_server_files(self):
        src='M isolated\nF main key:str->result [i64] str\n  R (asset_read key)\n'
        answer=self.client.call('run',source=src,input='README.md',
                                limits=dict(fuel=10000,max_input_bytes=1024,max_output_bytes=1024))
        self.assertEqual(answer['output'],{'tag':'err','error':'capability_denied'})
        row,=self.client.call('lookup',name='asset_read')['matches']
        self.assertIn('--asset-root',row['detail'])

    def test_lookup(self):
        tools=self.client.rpc('tools/list',{})['tools']
        self.assertSetEqual({t['name'] for t in tools},{t['name'] for t in CATALOG['tools']})
        for name in sorted(OPS):
            row,=self.client.call('lookup',name=name)['matches']
            self.assertEqual(name,row['name'])
            self.assertIn(row['signature'],NEW[row['uri']].read_text())
            self.assertTrue(row['detail'])
        entry,=self.client.call('lookup',name='decimal_round')['matches']
        self.assertIn('ties to even',entry['detail'])
        self.assertLess(len(entry['detail']),225)
        self.assertIn('1.02',entry['example'])
        self.assertEqual(self.client.call('lookup',name='not_a_builtin')['matches'],[])

    def test_module_guide(self):
        guide=NEW['apodexis://guide/modules'].read_text()
        src,dep=re.findall(r'```apodexis\n(.*?)```',guide,re.S)
        bundled=self.client.call('bundle',source=src,modules={'calc':dep})
        answer=self.client.call('run',source=bundled['source'],input=7,
                                limits=dict(fuel=10000,max_input_bytes=1024,max_output_bytes=1024))
        self.assertEqual(answer['output'],8)

    def test_compact_alias_is_local_to_dependency(self):
        entry='M root\nI h "helper"\nF lower s:str->str = "wrong"\nF main s:str->str = (h::clean s)\n'
        dep='M helper\nV clean\nF clean s:str->str = (lower (trim s))\n'
        src=self.client.call('bundle',source=entry,modules={'helper':dep})['source']
        reply=self.client.call('run',source=src,input=' HELLO ',
                               limits=dict(fuel=10000,max_input_bytes=1024,max_output_bytes=1024))
        self.assertEqual(reply['output'],'hello')

    def test_compact_pipeline(self):
        code = (Path(__file__).resolve().parents[1]/'examples/compact_pipeline.apx').read_text()
        for uri in ['language','compact','core']:
            page=self.client.rpc('resources/read',dict(uri='apodexis://spec/'+uri))['contents'][0]['text']
            for word in ['L?', '[fold ', '[E ', 'lower', '+=']:
                self.assertIn(word,page)
        tools=self.client.rpc('tools/list',{})['tools']
        self.assertIn('L?', next(t['description'] for t in tools if t['name']=='apodexis_verify'))
        verified=self.client.call('verify',source=code)
        canonical=verified['format']['response']['source']
        self.assertIn('(buf i64',canonical)
        self.assertIn('(str_upper_ascii',canonical)
        self.assertNotIn('L?',canonical)
        self.assertEqual(self.client.call('format',source=canonical)['source'],canonical)
        for text,want in [('[2,-1,3]',{'title':'SCORES','values':[4,6],'total':10}),
                          ('bad',{'title':'invalid','values':[],'total':0})]:
            results=[self.client.call('run',source=s,input=text,
                          limits=dict(fuel=10000,max_input_bytes=1024,max_output_bytes=1024)) for s in [code,canonical]]
            self.assertEqual(results[0]['output'],want)
            for field in ['source_hash','output_hash','contract_hash','fuel_used','output']:
                self.assertEqual(results[0][field],results[1][field])

    def test_projection_type_has_one_edit_site(self):
        code=('M demo\nT Row struct\n  n:i64\nF main xs:[i64]->[Row] = [E n xs : (Row :n)]\n'
              'X sample\n  A (= (main [3]) [(Row n=3)])\n')
        self.client.call('save',source=code,name='demo',description='Projection',mutation_id='one')
        edit=self.client.call('edit',name='demo',expected_version=1,
                              changes=[dict(op='rename',symbol='Row',new_name='Record')])
        preview=self.client.call('preview',name='demo',expected_version=1, edit_id=edit['edit_id'])
        self.assertIn('->[Record]',preview['added'])

    def test_plain_stdio(self):
        req=[('initialize',{}),('notifications/initialized',{}),('tools/list',{}),
             ('tools/call',dict(name='apodexis_lookup',arguments={'name':'sort_by'})),
             ('tools/call',dict(name='apodexis_find',arguments={'query':'group records by field'})),
             ('resources/read',{'uri':'apodexis://spec/index'})]
        data=''.join(json.dumps(dict(jsonrpc='2.0',method=m,params=p,**({} if i==1 else {'id':i})))+'\n'
                     for i,(m,p) in enumerate(req))
        out=subprocess.run([APP/'bin/apx-mcp'],input=data,capture_output=True,check=True,text=True,timeout=10)
        rows=[json.loads(s) for s in out.stdout.splitlines()]
        self.assertEqual([r['id'] for r in rows],[0,2,3,4,5])
        self.assertEqual(len(rows[1]['result']['tools']),15)
        self.assertNotIn('apodexis_save',{t['name'] for t in rows[1]['result']['tools']})
        self.assertEqual([r['result']['structuredContent']['matches'][0]['name'] for r in rows[2:4]],['sort_by','group_by'])
        self.assertEqual(rows[-1]['result']['contents'][0]['text'],NEW['apodexis://spec/index'].read_text())

    def test_find(self):
        for query,topic in [('builders','basic'),('arrays','collections')]:
            result=self.client.call('find',query=query,limit=1)
            self.assertTrue(result['matches'],query)
            self.assertEqual(result['matches'][0]['uri'],'apodexis://stdlib/'+topic)
        for q,first in [('group records by field','group_by'),('sortBy','sort_by'),('sha256','sha256'),
                        ('round money','decimal_round'),('parse csv','csv_parse'),('hash text','sha256_text'),
                        ('remove duplicates','unique'),('lookup map key','map_get'),('zip list','archive_zip_list')]:
            result=self.client.call('find',query=q,limit=3)
            self.assertEqual(result,self.client.call('find',query=q,limit=3))
            self.assertLessEqual(len(result['matches']),3)
            self.assertEqual(result['matches'][0]['name'],first,q)
        self.assertFalse(self.client.call('find',query='qzxvvunrelated')['matches'])
        self.assertEqual(len(self.client.call('find',query='decimal',limit=1)['matches']),1)
        self.assertEqual(self.client.call('find',query='decimal_roudn',limit=1)['matches'][0]['name'],'decimal_round')
        for tool,kw in [('find',{'query':'x','limit':v}) for v in [False,0,9,1.5]]+[
                ('lookup',{'name':'sort\0x'}),('find',{'query':'\t '}),('find',{'query':'x'*257}),
                ('find',{'query':'foo','extra':1}),('lookup',{'name':'foo','source':'other'})]:
            self.invalid('tools/call',dict(name='apodexis_'+tool,arguments=kw))
        self.assertTrue(self.client.call('find',query='hash')['matches'])

    def test_intent_and_operand_ranking(self):
        cases={
            'dedupe':'unique', 'remove repeated values':'unique', 'eliminate duplicate items':'unique',
            'read stdin':'cli_read', 'read standard input':'cli_read', 'write stdout':'cli_write',
            'write bytes to standard output':'cli_write', 'write text to stdout':'cli_print',
            'print to stderr':'cli_error', 'read a file':'fs_read', 'write a file':'fs_write',
            'delete key from dictionary':'map_remove', 'read file chunk':'fs_read_chunk',
            'encode UTF-8':'text_to_bytes', 'decode utf8 bytes':'bytes_to_text',
            'starts with':'str_starts_with', 'split a string':'str_split', 'strip whitespace':'str_trim',
            'convert json into typed records':'json_decode','select JSON pointer':'json_pointer',
            'rotation between two vectors':'quat_from_to', 'rotate a vector':'quat_rotate',
            'transpose a matrix':'mat_transpose', 'round half even':'decimal_round',
            'dedupe dedupe dedupe':'unique', 'READ   STDIN!':'cli_read',
            'deduplicate array':'unique', 'drop duplicate values':'unique',
            'write to stderr':'cli_error', 'write to standard error':'cli_error',
            'convert bytes to text':'bytes_to_text', 'convert text into bytes':'text_to_bytes',
            'split csv lines':'stream_csv_records','byte length of string':'#',
            'read a file incrementally':'fs_read_chunk', 'case insensitive':'str_lower_ascii',
        }
        for query,name in cases.items():
            with self.subTest(query=query):
                hits=self.client.call('find',query=query,limit=1)['matches']
                self.assertEqual([x['name'] for x in hits],[name])
        for name in sorted(OPS):
            with self.subTest(exact=name):
                self.assertEqual(self.client.call('find',query=name,limit=1)['matches'],
                                 self.client.call('lookup',name=name)['matches'])

    def test_companion_families(self):
        for query,primary,aux,op in [('query nested json','formats','text','str_starts_with'),
                                    ('typed csv rows','csv','collections','sort_by'),
                                    ('stream lines','stream','text','str_normalize'),
                                    ('read stdin','effects','binary','bytes_to_text'),
                                    ('read file chunk','effects','stream','stream_lines')]:
            with self.subTest(query=query):
                row,=self.client.call('find',query=query,limit=1)['matches']
                self.assertTrue(row['uri'].endswith('/'+primary))
                companion='apodexis://stdlib/'+aux
                self.assertIn(companion,row['detail'])
                def body(uri):return self.client.rpc('resources/read',{'uri':uri})['contents'][0]['text']
                self.assertIn(companion,body(row['uri']))
                self.assertIn(op,body(row['uri']))
                self.assertIn('('+op+' ',body(companion))
        hits=self.client.call('find',query='json pointer string prefix',limit=5)['matches']
        self.assertIn('str_starts_with',[x['name'] for x in hits])
        self.assertIn('json_pointer',[x['name'] for x in hits])

    def test_hints(self):
        for src,code,want in [('  R (sortBy xs rank)','N101','sort_by'),('  R (decimal_round "1.2" 2)','T101','mode'),
                              ('  (push xs 3)\n  R xs','P001','P out value'),('  L v []\n  R xs','T101','L v:[i64] []')]:
            data=self.client.rpc('tools/call',dict(name='apodexis_check',arguments=dict(source='M app\nF main xs:[i64]->[i64]\n'+src+'\n')))
            self.assertTrue(data['isError'])
            diag=data['structuredContent']['diagnostics'][0]
            self.assertEqual(diag['code'],code)
            self.assertIn(want,diag['message'])
            self.assertIn('span',diag)
        for expr in ['sortBy','(nonsensical_missing_function xs)']:
            response=self.client.rpc('tools/call',dict(name='apodexis_check',arguments=dict(source='M a\nF main xs:[i64]->[i64]\n  R '+expr+'\n')))
            self.assertNotIn('Suggested',response['structuredContent']['diagnostics'][0]['message'])
        legacy='M legacy\nF sortBy x:i64->i64\n  R x\nF main x:i64->i64\n  R (sortBy x)\n'
        self.assertEqual(self.client.call('check',source=legacy)['status'],'ok')
        self.assertEqual(self.client.call('run',source='M rounding\nF main->str\n  R (decimal_round "1.025" 2 2)\n',
                                          input=None,limits=dict(fuel=10000,max_input_bytes=100,max_output_bytes=100))['output'],'1.02')

    def test_parse_failure_survives_transport(self):
        bad='M broken\nF main->i64\n  (push out 2)\n  R 1\n'
        for method in ('verify','format','check','test','explain','pseudocode'):
            response=self.client.rpc('tools/call',dict(name='apodexis_'+method,arguments=dict(source=bad)))
            self.assertTrue(response['isError'])
            data=response['structuredContent']
            self.assertEqual(data,json.loads(response['content'][0]['text']))
            self.assertIn('P out value',json.dumps(data))
            self.assertIn('P001',json.dumps(data))
            if method in ('format','explain','pseudocode'):
                self.assertIsNone(data['source_hash'])

if __name__=='__main__':
    unittest.main()
