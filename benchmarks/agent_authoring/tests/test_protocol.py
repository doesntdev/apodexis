import sys
from pathlib import Path
import unittest
import tempfile
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import astra
from corpus import schedule, tasks, wire, decode
import run


class Protocol(unittest.TestCase):
    def test_interruption_is_not_a_retry(self):
        with tempfile.TemporaryDirectory() as d:
            f=Path(d)/'001-1-intent.json'
            run.put(f,{'prompt_hash':'incomplete'})
            with self.assertRaisesRegex(RuntimeError,'Unsettled'):
                run.propose(None,Path(d),'001-1','unchanged')
            with self.assertRaises(ValueError):
                run.put(f,{'prompt_hash':'different'})
            self.assertEqual(run.get(f),{'prompt_hash':'incomplete'})

    def test_route_and_usage(self):
        for bad in ['gpt-6.3-astra-900k','gpt-6-luna','auto',None]:
            with self.assertRaises(ValueError):
                astra.check_route(dict(model=bad,modelProvider='openai',reasoningEffort='medium',
                                       ephemeral=True,sandbox='readOnly',instructionSources=[]))
        good=dict(totalTokens=88,inputTokens=62,outputTokens=26,cachedInputTokens=32,reasoningOutputTokens=12)
        astra.check_usage(good)
        for bad in [dict(good,inputTokens=63),dict(good,totalTokens=False),dict(good,cachedInputTokens=89),{},dict(good,reasoningOutputTokens=-1)]:
            with self.assertRaises(ValueError):
                astra.check_usage(bad)

    def test_holdout_firewall(self):
        for row in schedule():
            t=tasks()[row['task']]
            s=run.prompt(t,row['lane'],{'prior':'OLD','apx':'NEW'})
            before=wire(t)
            copy=decode(before);copy['hidden']=[['NEVER_DISCLOSE',1234]]
            self.assertEqual(run.prompt(copy,row['lane'],{'prior':'OLD','apx':'NEW'}),s)
            self.assertNotIn('NEVER_DISCLOSE',s)
            self.assertIn(t['contract'],s)
            self.assertEqual(s.endswith('NEW'),row['lane']=='apx')
            self.assertEqual(s.endswith('OLD'),row['lane']=='prior')
        with self.assertRaises(ValueError):
            run.repair('base','code',dict(locked=True,feedback='no',hidden=[]))
        with self.assertRaises(ValueError):
            run.repair('base','code',dict(locked=False,feedback='no',hidden=[{'output':'secret'}]))

    def test_no_silent_extraction(self):
        self.assertEqual(astra.source('{"source":"a\\n"}'),'a\n')
        self.assertEqual(astra.source('{"source":"```abc```"}'),'```abc```')
        for raw in ['null','{}','{"source":true}','{"source":"a","other":2}', 'code']:
            with self.assertRaises(ValueError): astra.source(raw)
