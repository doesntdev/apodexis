"""Attribute exact o200k_base tokens by first byte, without normalizing input."""
import argparse
from bisect import bisect_right
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import sys

import tiktoken

ENCODING = 'o200k_base'

def profile(data, name):
    enc = tiktoken.get_encoding(ENCODING)
    source = data.decode('utf-8')
    tokens = enc.encode_ordinary(source)
    wire = json.dumps({'source': source}, ensure_ascii=False, separators=(',', ':'))
    pos = 0
    ends, categories = [], []
    for row in data.splitlines(keepends=True):
        pos += len(row)
        ends.append(pos)
        head = (row.split() or [b''])[0].decode()
        categories.append('comment' if head.startswith(';') else 'blank' if not head else
                          head if head in {'M','I','V','F','T','X','A','L','S','P','E','C','R','?',
                                           'L?','W','Z','ok','err','some','none','+=','-=','*='} else 'other')
    hits = Counter()
    lines = [0] * len(ends)
    offset = 0
    for token in tokens:
        i = bisect_right(ends, offset)
        lines[i] += 1
        hits[categories[i]] += 1
        offset += len(enc.decode_single_token_bytes(token))
    assert offset == len(data)
    return dict(path=name, sha256=sha256(data).hexdigest(), bytes=len(data), tokens=len(tokens),
                json_tokens=len(enc.encode_ordinary(wire)), constructs=dict(hits), line_tokens=lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('files', nargs='+', help='UTF-8 source files or - for stdin')
    parser.add_argument('--json', action='store_true')
    args = parser.parse_args()
    rows = [profile(sys.stdin.buffer.read() if f == '-' else Path(f).read_bytes(), f) for f in args.files]
    totals = {k: sum(row[k] for row in rows) for k in ('tokens','json_tokens','bytes')}
    counts = sum((Counter(r['constructs']) for r in rows), Counter())
    if args.json:
        print(json.dumps(dict(encoding=ENCODING, version=tiktoken.__version__, files=rows,
                              totals=totals, constructs=dict(counts)), sort_keys=True))
    else:
        print(f'{ENCODING} proxy, tiktoken {tiktoken.__version__} (not provider usage)')
        print(' source    JSON    bytes  file')
        for row in rows + [dict(path='TOTAL', **totals)]:
            print('{tokens:7} {json_tokens:7} {bytes:8}  {path}'.format(**row))
        print('By first byte of each token:', ' '.join(f'{k}:{v}' for k,v in counts.most_common()))


if __name__ == '__main__':
    main()
