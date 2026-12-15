"""Maintainer check for committed stdlib resources; never used by the compiler."""
import argparse
import json
from pathlib import Path
import re
import textwrap
from agent_docs import ROUNDING, generate

ROOT = Path(__file__).resolve().parents[1]
OPS = ROOT / 'runtime/stdlib'
CAT = ROOT / 'resources/schemas/mcp-agent-catalog.v1.json'
STD = ROOT / 'resources/stdlib.md'
MARKER = '<!-- generated extension signatures: tools/sync_stdlib.py -->'


def extensions():
    groups = re.findall(r'^#include "(\w+)\.def"', (OPS / 'registry.def').read_text(), re.M)
    assert len(groups) == len(set(groups)) and 'collections' in groups
    for group in groups:
        for line in (OPS / (group + '.def')).read_text().splitlines():
            if not line.strip() or line.strip().startswith(('/*', '//')):
                continue
            match = re.fullmatch(r'\s*APX_OP\(\s*(\d+)\s*,\s*(\w+)\s*,(.*)\)\s*', line)
            if not match:
                raise ValueError(line)
            num, name, rest = match.groups()
            args, result, summary = json.loads('[' + rest + ']')
            if args == '*':
                assert result == '*'
            else:
                assert 1 <= len(args.split(',')) <= 3
                for t in args.split(',') + [result]:
                    assert re.fullmatch(r'[AMOR]*[ISFB]', t), (name, t)
            yield group, dict(name=name, category='host-effect' if int(num) >= 1000 else 'pure-library',
                              summary=summary, opcode=int(num)), args, result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--write', action='store_true', help='update the tracked static resources')
    args = p.parse_args()
    doc = CAT.read_text()
    original = json.loads(doc)['builtins']
    legacy = [x for x in original if x.get('opcode',0) < 58 or 1001 <= x.get('opcode',0) <= 1009]
    assert len(legacy) == 66 and legacy[-1]['opcode'] == 57
    definitions = list(extensions())
    rows = [(group, spec) for group, spec, _, _ in definitions]
    entries = legacy + [v for _,v in rows]
    assert len(entries) == len({x['name'] for x in entries})
    ids = [v['opcode'] for _,v in rows]
    assert len(set(ids)) == len(ids) and all(58 <= n < 1000 or n >= 1010 for n in ids)
    generated = ',\n'.join(textwrap.indent(json.dumps(v, ensure_ascii=False, indent=2), '    ') for _,v in rows)
    left = doc.index('    }',doc.index('"opcode": 57\n'))+5
    right = doc.index('\n  ],\n  "protocol_schemas"',left)
    updated = doc[:left]+',\n'+generated+doc[right:]
    assert json.loads(updated)['builtins'] == entries
    lines = [STD.read_text().split(MARKER)[0].rstrip(), '', MARKER, '', '## Extended standard library', '',
             'The following are additional checked operations. Existing declarations of the same name take precedence.',
             'Only named `filter` predicates are callable as arguments. Selectors are literal field names.',
             'Map builders use `(buf map T capacity)`; `map_push` returns a new builder snapshot.',
             'Sorting is stable. `unique` preserves first occurrences. Input arrays remain unchanged.',
             'Memory, output, depth and fuel exhaustion are terminal even for result-returning operations.']
    prior = None
    for group, spec in rows:
        if prior != group:
            lines += ['', '### '+group.title(), '']
            if group == 'math':
                lines += ['Decimal scale 0..9. '+ROUNDING+' Arithmetic requires inputs exactly representable at the specified scale.', '']
            prior = group
        lines.append('- `'+spec['name']+'`: '+spec['summary'])
    pages, _ = generate(entries, {spec['name']:(group, a, r) for group,spec,a,r in definitions})
    failed = []
    for path, text in [(CAT, updated), (STD, '\n'.join(lines)+'\n'), *pages.items()]:
        if not path.is_file() or path.read_text() != text:
            if args.write:
                path.parent.mkdir(parents=True,exist_ok=True)
                path.write_text(text)
            else:
                failed.append(path.name)
    if failed:
        raise SystemExit('stale resources: '+', '.join(failed))
    print(f'{len(entries)} distinct builtins; {len(rows)} extension signatures match the catalog and stdlib.')


if __name__ == '__main__':
    main()
