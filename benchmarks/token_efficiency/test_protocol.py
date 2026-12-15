import unittest
from collections import Counter
from pathlib import Path
import tempfile

import campaign as c

class Protocol(unittest.TestCase):
    def test_rotation_and_shared_intent(self):
        rows=c.schedule()
        self.assertEqual(len(rows),108)
        self.assertEqual(Counter((r['task'],r['lane'],r['slot']) for r in rows),
                         Counter((t,l,i) for t in c.tasks() for l in c.LANES for i in range(3)))
        for t in c.tasks().values():
            guides={'prior':'same text','apx':'same text'}
            self.assertEqual(c.prompt(t,'apx',guides),c.prompt(t,'prior',guides))
            for lane in c.LANES:
                self.assertIn(c.BREVITY,c.prompt(t,lane,guides))
    def test_real_lock_rejects_wrong_fixture(self):
        task=c.tasks()['queue']
        src='def main(xs): return []\n'
        bad=c.evaluate('py',task,src)
        self.assertFalse(bad['locked'])
        self.assertFalse(bad['hidden'])
        self.assertFalse(c.verify_eval('py',task,src,bad)['success'])
        bad['success']=True
        with self.assertRaises(ValueError): c.verify_eval('py',task,src,bad)
    def test_uncertain_request_cannot_dispatch(self):
        with tempfile.TemporaryDirectory() as d:
            c.put(Path(d)/'abc-intent.json',{})
            with self.assertRaisesRegex(RuntimeError,'Unsettled'):c.propose(None,Path(d),'abc','hello')
    def test_limit_and_quality_denominators(self):
        def lane(source, output, first=36, exact=36):
            return dict(source=source, output=output, first=first, exact=exact)
        a=lane(70,80);b=lane(100,120);p=lane(90,100)
        self.assertTrue(all(c.targets(a,b,p).values()))
        self.assertFalse(any(c.targets(lane(70,80,35,35),b,p).values()))
        self.assertFalse(any(c.targets(lane(0,0,0,0),b,p).values()))
        self.assertFalse(c.targets(lane(71,80),b,p)['source'])

if __name__=='__main__':unittest.main()
