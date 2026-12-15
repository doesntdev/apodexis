import sys
from pathlib import Path
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import study as s
import review as v
from corpus import wire,decode


class Audit(unittest.TestCase):
    def test_retained_lookup(self):
        t=s.corpus()['repair_round']
        trace,docs,fb=s.retrieve(t,'adaptive',None)
        pages={q['request']['params']['uri']:q['response']['result']['contents'][0]['text']
               for q in trace['rpc'] if q['request']['method']=='resources/read'}
        guide,message,counts=v.decode_trace(t,'adaptive',None,trace,pages)
        self.assertEqual((guide,message),(docs,fb))
        self.assertEqual(counts['lookup'],1)
        self.assertEqual(counts['find'],1)
        self.assertEqual(counts['read'],3)
        for mutation in ('missing','misroute','response','input','ordinal'):
            tr=decode(wire(trace));rpc=tr['rpc']
            if mutation=='missing':rpc.pop()
            elif mutation=='misroute':rpc[3]['request']['params']['arguments']['query']='something else'
            elif mutation=='response':rpc[-1]['response']['result']['structuredContent']['matches'][0]['detail']='other'
            elif mutation=='input':rpc[1]['response']['result']['contents'][0]['text']='guessed'
            elif mutation=='ordinal':rpc[1]['response']['id']=True
            with self.assertRaises(ValueError):v.decode_trace(t,'adaptive',None,tr,pages)

    def test_unrelated_server_and_prefix_only_match(self):
        t=s.corpus()['repair_rank']
        trace,_,_=s.retrieve(t,'progressive',None)
        pages={q['request']['params']['uri']:q['response']['result']['contents'][0]['text']
               for q in trace['rpc'] if q['request']['method']=='resources/read'}
        for mutation in ('server','prefix'):
            with self.subTest(mutation=mutation):
                tr=decode(wire(trace));rpc=tr['rpc']
                if mutation=='server':
                    rpc[0]['response']['result']['serverInfo']['name']='unrelated'
                else:
                    raw=rpc[3]['response']['result']
                    hit=raw['structuredContent']['matches'][0]
                    self.assertEqual(hit['name'],'sort_by')
                    hit['name']='sort'
                    raw['content'][0]['text']=wire(raw['structuredContent'])
                with self.assertRaises(ValueError):v.decode_trace(t,'progressive',None,tr,pages)

    def test_failure_gate(self):
        rows=[dict(arm=arm,task=k,first=True,success=True,guide=1000 if arm=='full' else 180)
              for arm in s.ARMS for k in s.corpus() for _ in range(3)]
        self.assertTrue(v.accept(rows,'adaptive'))
        rows[-1]['first']=False
        self.assertFalse(v.accept(rows,'adaptive'))
        rows[-1]['first']=True;rows[-1]['success']=False
        self.assertFalse(v.accept(rows,'adaptive'))
        rows[-1]['success']=True;rows[-1]['guide']=12000
        self.assertFalse(v.accept(rows,'adaptive'))

    def test_public_negative(self):
        t=s.corpus()['repair_sums']
        ev=s.evaluate('apx',t,t['broken'])
        self.assertFalse(v.verify_eval('apx',t,t['broken'],ev)['locked'])
        self.assertIn('P out value',s.public_feedback(ev,'adaptive')[0])
        self.assertNotIn('P out value',s.public_feedback(ev,'progressive')[0])
