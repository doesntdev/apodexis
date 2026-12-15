import sys
from pathlib import Path
import unittest
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import corpus as c
import adapters as a


class Contracts(unittest.TestCase):
    def test_rotation(self):
        rows=c.schedule()
        self.assertEqual(len(rows),120)
        self.assertEqual(len({(r['task'],r['lane'],r['repeat']) for r in rows}),120)
        for t,v in c.tasks().items():
            self.assertEqual(sum(x['task']==t for x in rows),12 if v['previous'] else 9)
            self.assertGreaterEqual(len(v['hidden']),5)
            self.assertTrue(set(c.wire(x) for x,_ in v['public']).isdisjoint(c.wire(x) for x,_ in v['hidden']))
            for l in ('apx','py','js'):
                self.assertEqual(sorted(x['position'] for x in rows if x['task']==t and x['lane']==l), [0,1,2])

    def test_exact_types(self):
        for wrong in (False,0.0,[],[0],{'a':0}):
            self.assertFalse(c.exact(0,wrong))
        self.assertFalse(c.exact([0,1],[1,0]))
        self.assertTrue(c.exact({'one':1,'two':2},{'two':2,'one':1}))
        for text in ('{"k":true,"k":0}','NaN','1e999'):
            with self.assertRaises(ValueError): c.decode(text)

    def test_network_and_workspace_isolation(self):
        verdict=a.script('py', 'def main(x):\n    import os\n    return os.environ\n', 1)
        self.assertFalse(verdict['ok'])
        verdict=a.script('js','function main(x) { return process.env; }',1)
        self.assertFalse(verdict['ok'])

    def test_public_failure_never_opens_holdouts(self):
        for lane,src in [('py','def main(x): return []'),('js','function main(x){return [];}'),
                         ('apx','M bad\nF main x:[i64]->[i64]\n  R []\n')]:
            r=a.evaluate(lane,c.tasks()['queue'],src)
            self.assertFalse(r['locked'])
            self.assertFalse(r['hidden'])
            self.assertTrue(r['feedback'])

    def test_public_pass_does_not_mean_success(self):
        t=c.tasks()['queue']
        source='def main(x):\n    return '+repr(t['public'][0][1])+' if x else []'
        result=a.evaluate('py',t,source)
        self.assertTrue(result['locked'])
        self.assertFalse(result['success'])
        self.assertEqual(result['feedback'],'')
        self.assertEqual(len(result['hidden']),len(t['hidden'])*2)

    def test_compiler_rejection(self):
        r=a.evaluate('apx',c.tasks()['queue'],'M test\nF main x:[i64]->[i64]\n  R (missing x)\n')
        self.assertFalse(r['locked'])
        self.assertIn('N101',r['feedback'])

    def test_edit_uses_saved_source(self):
        r=a.evaluate('apx',c.tasks()['cap_edit'],'F adjust n:i64->i64\n  ? (< n 0)\n    R 0\n  ? (> n 80)\n    R 80\n  R n\n')
        self.assertTrue(r['success'],r['feedback'])
        self.assertEqual(r['edit']['version'],2)
        self.assertEqual(len(r['hidden']),len(c.tasks()['cap_edit']['hidden'])*2)
