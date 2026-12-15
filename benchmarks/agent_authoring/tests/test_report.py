import unittest
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import report


class Summary(unittest.TestCase):
    def test_summary_keeps_failed_attempts(self):
        def entry(stages,success,out):
            return dict(attempts=stages,locked=stages[-1]=='held_out',success=success,
                        usage=dict(inputTokens=100,outputTokens=out,totalTokens=100+out,
                                   cachedInputTokens=20,reasoningOutputTokens=0),
                        source_bytes=50,source_hash='a',program_bytes=80,model_ns=2000000000,
                        adapter_ns=2000000,compile_ns=None,samples=[1000000,2000000],
                        runtime_errors=0,replay_drift=0,fuel=[],mismatches=0 if success else 1)
        rows=[entry(['check','held_out'],True,86),entry(['held_out'],False,122),entry(['check']*3,False,171)]
        stats=report.summary(rows)
        self.assertEqual(stats['first'],0)
        self.assertEqual(stats['locked'],2)
        self.assertEqual(stats['exact'],1)
        self.assertEqual(stats['repairs'],3)
        self.assertEqual(stats['false_positive'],1)
        self.assertEqual(stats['output_per_success'],379)
        self.assertEqual(stats['total_per_success'],679)
        self.assertEqual(stats['input_tokens'],300)
        self.assertEqual(stats['cached_input'],60)
        self.assertIsNone(report.summary(rows[1:])['total_per_success'])
