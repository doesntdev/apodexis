import os
from pathlib import Path
import subprocess
import sys
import unittest

from fixtures import HERE, workloads, checked


class Reports(unittest.TestCase):
    def test_rejects_wrong_type_count_content_and_duplicate_fields(self):
        _, _, expected = next(workloads())
        for wrong in [b'[]', b'[{"valid":1,"errors":[]}]', b'[{"valid":true,"errors":["bad"]}]',
                      b'[{"valid":false,"valid":true,"errors":[]}]']:
            with self.assertRaises(ValueError):
                checked(wrong, expected)

    def test_incomplete_and_changed_runs(self):
        from measure import schedule, verify
        self.assertEqual(len(list(schedule())), 81)
        with self.assertRaises(ValueError):
            verify({'rows': [], 'protocol': {}})
        saved = HERE/'results.json'
        if saved.is_file():
            import json
            for field, val in [('round', 200), ('elapsed_ns', 0), ('output_sha256', 'wrong'),
                               ('input_sha256', 'wrong'), ('name', 'Other'), ('count', 42)]:
                run = json.loads(saved.read_bytes())
                run['rows'][0][field] = val
                with self.assertRaises(ValueError):
                    verify(run)
            for how in ('drop', 'duplicate'):
                run = json.loads(saved.read_bytes())
                if how == 'drop':
                    run['rows'].pop()
                else:
                    run['rows'][1] = run['rows'][0]
                with self.assertRaises(ValueError):
                    verify(run)
            verify(json.loads(saved.read_bytes()))

    def test_applications(self):
        for lang, command in commands().items():
            for size, data, expected in [*workloads(), (0,b'[]',b'[]')]:
                with self.subTest(language=lang, documents=size):
                    completed = subprocess.run(command, input=data, capture_output=True, timeout=20)
                    self.assertEqual(completed.returncode, 0, completed.stderr[:300])
                    self.assertFalse(completed.stderr, completed.stderr[:300])
                    checked(completed.stdout, expected)


def commands():
    out = Path(os.environ['BATCH_BUILD']).resolve()
    return {'Apodexis': [str(out/'validator')],
            'Python': [os.environ.get('PYTHON_BIN', sys.executable), str(HERE/'validator.py')],
            'Java': [str(Path(os.environ['JAVA_HOME'])/'bin/java'), '-cp',
                     str(out) + os.pathsep + os.environ['JACKSON'], 'Validator']}


if __name__ == '__main__':
    unittest.main()
