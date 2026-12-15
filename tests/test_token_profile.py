import json
from pathlib import Path
import subprocess
import sys
import unittest

class Profile(unittest.TestCase):
    def test_exact_count_and_no_lost_whitespace(self):
        root = Path(__file__).resolve().parents[1]
        cmd = [sys.executable, '-B', str(root/'tools/token_profile.py'), '--json', '-']
        for text, expected in [('  R (* value 2)\n', 7), ('  R (* v 2)\n', 7), ('', 0), ('M a\r\n\r\n; 🙂\n', None)]:
            p = subprocess.run(cmd, input=text.encode(), capture_output=True)
            self.assertEqual(p.returncode, 0, p.stderr)
            row = json.loads(p.stdout)['files'][0]
            self.assertEqual(row['bytes'], len(text.encode()))
            if expected is not None:
                self.assertEqual(row['tokens'], expected)
            self.assertEqual(sum(row['constructs'].values()), row['tokens'])
            self.assertGreater(row['json_tokens'], row['tokens'])
            self.assertEqual(len(row['sha256']), 64)

if __name__ == '__main__':
    unittest.main()
