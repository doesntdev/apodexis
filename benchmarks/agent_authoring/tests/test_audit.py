import sys
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import audit
from adapters import evaluate
from corpus import tasks, wire, decode


class AuditTests(unittest.TestCase):
    def test_real_output_cannot_be_replaced(self):
        t=tasks()['queue']
        for lane,source in [('py','def main(x): return list(dict.fromkeys(n for n in x if n>0))[::-1]'),
                            ('apx','M probe\nF positive x:i64->bool\n  R (> x 0)\nF main xs:[i64]->[i64]\n  R (reverse (unique (filter xs positive)))\n')]:
            r=evaluate(lane,t,source)
            self.assertTrue(audit.verify_eval(lane,t,source,r)['success'])
            for mutation in ('change','drop','order','status','replay'):
                bad=decode(wire(r))
                if mutation=='change': bad['hidden'][0]['output']=[False]
                if mutation=='drop': bad['hidden'].pop()
                if mutation=='order': bad['hidden'].reverse()
                if mutation=='status': bad['success']=False
                if mutation=='replay': bad['hidden'][0]['replay']=True
                with self.assertRaises(ValueError,msg=mutation): audit.verify_eval(lane,t,source,bad)

    def test_public_false_confidence(self):
        t=tasks()['queue']
        src='def main(x): return [3,2,9] if x else []'
        v=audit.verify_eval('py',t,src,evaluate('py',t,src))
        self.assertTrue(v['locked'])
        self.assertFalse(v['success'])
        self.assertGreater(v['mismatches'],0)

    def test_rejected_candidate(self):
        t=tasks()['queue']
        for lane,src in [('apx','M sample\nF main a:i64->i64\n  R missing\n'),('py','def main(x): return None')]:
            r=evaluate(lane,t,src)
            self.assertFalse(audit.verify_eval(lane,t,src,r)['locked'])
            r['locked']=True
            with self.assertRaises(ValueError): audit.verify_eval(lane,t,src,r)

    def test_failure_denominator(self):
        self.assertIsNone(audit.per_success([100,30],0))
        self.assertEqual(audit.per_success([100,30],1),130)
        self.assertEqual(audit.per_success([100,30],2),65)
