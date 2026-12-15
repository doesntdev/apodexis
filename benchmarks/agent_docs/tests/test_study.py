import sys
from pathlib import Path
import tempfile
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import study as s
from corpus import decode, wire


class Study(unittest.TestCase):
    def test_complete_schedule(self):
        rows=s.schedule()
        self.assertEqual(len(rows),216)
        self.assertEqual(len({(r['task'],r['repeat'],r['arm']) for r in rows}),216)
        for arm in s.ARMS:
            self.assertEqual(len([r for r in rows if r['arm']==arm]),54)
        for key,t in s.corpus().items():
            self.assertGreaterEqual(len(t['hidden']),5,key)
            self.assertTrue(set(wire(x) for x,_ in t['public']).isdisjoint(wire(x) for x,_ in t['hidden']))

    def test_real_guides_and_firewall(self):
        for k,t in s.corpus().items():
            for arm in s.ARMS:
                reads=s.requests_for(t,arm)
                self.assertTrue(reads)
                copy=decode(wire(t));copy['hidden']=[['HIDDEN-MARKER',42]]
                self.assertEqual(s.requests_for(copy,arm),reads)
                self.assertEqual(s.task_prompt(copy),s.task_prompt(t))
                self.assertNotIn('HIDDEN-MARKER',s.task_prompt(copy))
                if arm=='full': self.assertEqual(len(reads),3)
                if arm=='compact': self.assertEqual(len(reads),1)
                if arm=='progressive': self.assertEqual(reads,s.requests_for(t,'adaptive'))

    def test_qualify(self):
        self.assertEqual(s.controls(),6)

    def test_no_leak_or_retry(self):
        with self.assertRaises(ValueError): s.public_feedback({'locked':True,'hidden':[1]},'adaptive')
        v='unknown symbol, type, field or callable. Suggested: (sort_by [Row] field) -> [Row].'
        self.assertNotIn('Suggested',s.project(v,'progressive'))
        self.assertIn('Suggested',s.project(v,'adaptive'))
        self.assertEqual(s.project('unrelated problem','full'),'unrelated problem')

    def test_empty_and_wrong_source(self):
        for s0 in ['','M x\nF main x:i64->i64\n  R bad\n']:
            r=s.evaluate('apx',s.corpus()['queue'],s0)
            self.assertFalse(r['locked'])
            self.assertFalse(r['hidden'])
            self.assertTrue(s.public_feedback(r,'full'))

if __name__=='__main__':unittest.main()
