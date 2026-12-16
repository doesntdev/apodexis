"""Shared workloads and full-result checks. No timing or implementation imports."""
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
CASES = HERE.parents[1] / 'examples/config-validator/cases.json'


def encode(value):
    return json.dumps(value, ensure_ascii=False, allow_nan=False, sort_keys=True,
                      separators=(',', ':')).encode()


def workloads():
    rows = json.loads(CASES.read_bytes())['cases']
    excluded = {r['id'] for r in rows if 'expected_output' not in r}
    assert excluded == {'input-limit-minus-one', 'output-limit-minus-one', 'zero-fuel', 'wrong-outer-json-type'}
    cases = [(r['input'], r['expected_output']) for r in rows if 'expected_output' in r]
    assert len(cases) == 51 and all(isinstance(x, str) for x, _ in cases)
    assert rows[0]['id'] == 'development' and cases[0][1]['valid'] is True
    for batch in [cases[:1], cases, cases * 100]:
        yield len(batch), encode([x for x, _ in batch]), encode([y for _, y in batch])


def checked(raw, expected):
    def unique(pairs):
        result = dict(pairs)
        if len(result) != len(pairs):
            raise ValueError('Duplicate key in report')
        return result
    got = encode(json.loads(raw.decode(), object_pairs_hook=unique))
    if got != expected:
        raise ValueError('Report values, count, order or types differ')
    return got
