import sys
import tempfile
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import costs



class Costs(unittest.TestCase):
    def test_account_child(self):
        with tempfile.TemporaryDirectory() as path:
            exe=costs.build_launcher(Path(path))
            result=costs.measure(exe,'py','def main(x): return x+2',40,None)
            self.assertEqual(result['output'],42)
            self.assertGreater(result['cpu_us'],0)
            self.assertGreater(result['peak_kib'],0)
            self.assertGreater(result['ns'],0)
            self.assertEqual(result['exit'],0)
            with self.assertRaises(ValueError):
                costs.measure(exe,'py','def main(x): return 1/0',0,None)

    def test_refuse_mismatched_sample(self):
        valid=dict(id=1,index=0,output=0,ns=8,peak_kib=12,cpu_us=1,exit=0,stdout='0\n')
        costs.validate_sample(valid,1,0,0,'py')
        for key,new in [('output',False),('stdout','1'),('ns',0),('peak_kib',None),('index',1),('exit',2)]:
            with self.assertRaises(ValueError):
                costs.validate_sample(dict(valid,**{key:new}),1,0,0,'py')
