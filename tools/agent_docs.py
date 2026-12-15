"""Maintainer-only renderer. The compiler and packaged server use static data."""
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
DIR = ROOT / 'resources/agent'
FAMILIES = {
    'basic': 'arithmetic, comparisons, casts, builders, variants',
    'collections': 'arrays, maps, records, sort, filter, unique, index and group',
    'text': 'UTF-8, split, join, normalize, regex, format, parse numbers',
    'math': 'f64 trigonometry, vectors, matrices, quaternions, decimals, statistics',
    'csv': 'CSV parse, encode, select, typed table and CSV decoding',
    'dates': 'calendar arithmetic, UTC timestamps, ISO durations',
    'binary': 'byte arrays, endian codecs, JSON fragments, Base64, hex, SHA-256',
    'formats': 'typed JSON, projection, JSON Pointer, XML, YAML',
    'archive': 'in-memory gzip and ZIP',
    'stream': 'incremental line and CSV framing',
    'effects': 'CLI streams, denied-by-default file, network, SQLite, key and system calls',
}
GUIDES = {'editing':'saved tools, versions, replace a declaration and preview',
          'modules':'imports, exports and inline bundles', 'effects':'operator policies and host boundaries'}
NOTES = {
    'basic':'N means matching i64 or f64, T/U are placeholders. Operators are prefix. Both boolean operands run. Checked indexing and builder capacity trap.',
    'collections':'T is a concrete type; Row a struct. Scalar sort keys: i64, f64, bool, str. Sort ascending, stable; strings compare UTF-8 bytes. unique keeps first occurrences. Only filter accepts a function name. Field selectors are literal. group_by preserves row order. index_by and map_finish reject duplicate keys. Map keys enumerate sorted; insertion returns a new value.',
    'text':'str_chars, str_char, str_slice and str_find use Unicode scalar positions; #, pad widths and regex_search use UTF-8 bytes. Case folding and whitespace are ASCII. Regex supports ^ $ . ASCII classes/ranges and ? * +, no alternation or groups. Match covers all input; search returns first byte offset or -1. str_format substitutes {} and escapes {{ }}. Empty delimiters/needles for splitting/replacement trap.',
    'math':'Spatial functions: finite f64, radians, right handed. Vectors [f64], matrices [[f64]] by row, quaternion xyzw. Invalid shapes, domains or nonfinite results trap. Decimal functions: canonical signed decimal strings, scale 0..9, signed i64 scaled result. Modes: 0 truncate, 1 nearest ties away, 2 nearest ties to even, 3 floor. Round inputs to scale before exact-scale arithmetic. Multiply/divide truncate. Invalid decimals, scale, domain, overflow or empty statistics trap. Statistics: 1..4096 items, population unless sample specified.',
    'csv':'Rows must be rectangular. Comma delimiter; doubled quotes, quoted multiline cells, LF/CRLF. csv_encode emits LF without trailing newline. Typed rows: pass a flat struct name, not a string. First row must name all fields once, any order. Cells: str, i64, f64, bool (true/false); no trimming. Check err before using output.',
    'dates':'Proleptic Gregorian YYYY-MM-DD, years 0001..9999. Dates are days since 1970-01-01. Timestamps are Unix seconds, strict YYYY-MM-DDTHH:MM:SSZ or ±HH:MM up to 14:00. Format UTC. No leap seconds, fractions or local timezone. Month addition clamps. ISO durations use whole seconds (days, hours, minutes, seconds).',
    'binary':'Pack/unpack words: signed i32/i64, unsigned u16/u32, finite IEEE f32/f64. le/be byte order. Float packing accepts arrays. Out-of-range fields trap. Bytes = [i64], each 0..255. Base64 is canonical standard padded, including zero spare bits. Hex is even-length lowercase. Invalid bytes trap in hashing; validate first. sha256_join hashes raw concatenation. NUL is valid UTF-8.',
    'formats':'json_decode requires exact fields; json_decode_fields ignores extra struct fields recursively, still requires declared ones. Pass the type itself, not a string. JSON Pointer returns encoded JSON text; escape ~ as ~0 and / as ~1. XML returns a tree with name, attributes, text, children; no DTD. YAML supports only flat block maps. Use json_decode on returned JSON text.',
    'archive':'Bytes are [i64] in 0..255. One gzip member, one named ZIP output, multiple ZIP entries readable. Relative safe file names only. No extraction to disk. 8 MiB and expansion bounds apply.',
    'stream':'Pass carry, next UTF-8 chunk and final bool. First output item is next carry; remainder are complete records. Final flush emits a trailing fragment. LF/CRLF; CSV preserves quoted newlines. 1 MiB carry, 8 MiB combined, at most 100000 records.',
    'effects':'Only build --cli enables cli_* streams; otherwise reads return err capability_denied and writes return 77. Other host operations return err capability_denied in authoring MCP and source tests. No ambient access. See apodexis://guide/effects for CLI/serving distinctions.',
}
# These compiler intrinsics have no monomorphic registry signature.
SPECIAL = {
    **{n:'N N -> N' for n in '+ - * /'.split()}, '%':'i64 i64 -> i64',
    **{n:'N N -> bool' for n in '< <= > >='.split()}, '=':'T T -> bool', '!=':'T T -> bool',
    '!':'bool -> bool', '&':'bool bool -> bool', '|':'bool bool -> bool', 'cat':'str str -> str',
    '#':'array_or_str -> i64', '@':'[T] i64 -> T', '.':'Row field -> field_type',
    'buf':'T capacity:i64 -> builder T', 'push':'builder T, T -> builder T',
    'finish':'builder T -> [T]', 'cap':'builder T -> i64', 'count':'builder T -> i64',
    'i64':'N -> i64', 'f64':'N -> f64', 'ok':'T -> result T U', 'err':'U -> result T U',
    'some':'T -> option T', 'none':' -> option T', 'map':'T -> map T',
    'with':'Row field=value ... -> Row', 'json_decode':'T str -> result T str',
    'json_decode_fields':'T str -> result T str', 'json_encode':'T -> str',
    'map_get':'map T, str -> option T', 'map_put':'map T, str, T -> map T',
    'map_remove':'map T, str -> map T', 'map_has':'map T, str -> bool',
    'map_keys':'map T -> [str]', 'map_values':'map T -> [T]',
    'array_get':'[T] i64 -> option T', 'array_set':'[T] i64 T -> [T]',
    'array_slice':'[T] start:i64 count:i64 -> [T]', 'array_cat':'[T] [T] -> [T]',
    'sort':'[T] -> [T]', 'reverse':'[T] -> [T]', 'unique':'[T] -> [T]',
    'sum':'[N] -> N','min':'[T] -> option T','max':'[T] -> option T',
    'contains':'[T] T -> bool', 'sort_by':'[Row] field -> [Row]',
    'group_by':'[Row] field:str -> map [Row]', 'index_by':'[Row] field:str -> result map Row str',
    'filter':'[T] predicate:T->bool -> [T]', 'map_push':'builder map T, str, T -> builder map T',
    'map_finish':'builder map T -> result map T str', 'table_decode':'Row [[str]] -> result [Row] str',
    'csv_decode':'Row str -> result [Row] str', 'clock_ms':' -> result i64 str',
}
EXAMPLES = {
    'sort_by':'(sort_by rows salary)', 'group_by':'(group_by rows team)',
    'index_by':'(index_by rows id)', 'filter':'(filter rows active)', 'unique':'(unique [2 2 1]) => [2 1]',
    'decimal_round':'(decimal_round "1.025" 2 2) => "1.02"', 'decimal_total':'(decimal_total ["1.50" "2"] 2) => "3.50"',
    'array_slice':'(array_slice [2 3 4] 1 2) => [3 4]', 'map_get':'(map_get counts "red")',
    'push':'P out value', 'csv_decode':'(csv_decode Sale text)', 'table_decode':'(table_decode Sale rows)',
    'str_normalize':'(str_normalize " A  B ") => "a b"', 'str_join':'(str_join ["a" "b"] ",") => "a,b"',
    'date_parse':'(date_parse "1970-01-01") => (ok 0)', 'base64_decode':'(base64_decode "YQ==") => (ok [97])',
    'stream_lines':'(stream_lines "" "abc" false) => (ok ["abc"])',
    'json_decode':'(json_decode [Point] text)', 'json_decode_fields':'(json_decode_fields Row text)',
    'json_pointer':'(json_pointer document "/items/0")', 'with':'(with point x=3)',
}
ALIAS = {
    'buf':'builders allocate buffer capacity', 'array_get':'arrays access lookup index safe',
    'group_by':'group records by field partition bucket categorize', 'index_by':'index records by key dictionary lookup',
    'sort_by':'sort records by field order rank', 'unique':'remove duplicates deduplicate distinct dedup',
    'map_get':'lookup map key fetch', 'map_put':'insert update dictionary key', 'filter':'select rows predicate keep',
    'decimal_round':'round money cents financial bankers rounding', 'decimal_total':'sum money currency total',
    'str_normalize':'clean normalize whitespace lowercase spaces', 'str_join':'join strings separator concatenate',
    'sha256_text':'hash text string checksum digest', 'sha256':'hash bytes checksum digest',
    'csv_parse':'parse csv read spreadsheet', 'csv_decode':'typed csv rows convert schema',
    'date_add_months':'calendar months clamp', 'timestamp_parse':'parse iso utc time offset',
    'archive_zip_list':'list zip filenames', 'archive_gzip_decode':'decompress gunzip inflate',
    'stream_lines':'stream split lines chunk', 'stream_csv_records':'chunked quoted csv lines stream',
    'json_pointer':'query nested json path select', 'sqlite_query':'database sql select',
    'regex_search':'pattern search match position', 'str_split':'tokenize delimiter split',
}


def ty(code):
    if len(code)==1:
        return dict(S='str',I='i64',F='f64',B='bool')[code]
    return {'R':'result {} str','A':'[{}]','M':'map {}','O':'option {}'}[code[0]].format(ty(code[1:]))


def family(name,code,group):
    if code>=1000: return 'effects'
    if group=='spatial': return 'math'
    if group=='wire': return 'binary'
    if group: return 'csv' if group=='table' else group
    if name.startswith('json_'): return 'formats'
    if name.startswith(('str_', 'parse_')): return 'text'
    if name.startswith(('array_', 'map')) or name=='with': return 'collections'
    return 'basic'


def signature(name,summary,types):
    if name in SPECIAL:
        args,ret=SPECIAL[name].split(' -> ')
    elif types:
        params,output=types
        labels=summary.split(')',1)[0].split()[1:]
        args=[]
        assert len(labels)==len(params.split(',')),(name,labels,params)
        for label,kind in zip(labels,params.split(',')):
            t=ty(kind)
            args.append(label+':'+t if label in {'scale','mode','exponent','start','count','target','pad_byte','width','final','amount','year','month','day','pattern','offset','needle','replacement','separator','headers','pointer','capacity','carry','chunk'} else t)
        args=' '.join(args);ret=ty(output)
    else:
        args,ret=summary.split(';',1)[0].rstrip('.').split(' -> ')
        args=re.sub(r'\b(str|i64) (\w+)',r'\2:\1',args.replace('nonempty ',''))
    return '('+name+(' '+args.replace(',','') if args else '')+') -> '+ret


def generate(entries,registry):
    rows=[]
    for i,entry in enumerate(entries):
        name=entry['name'];summary=entry['summary'];code=entry.get('opcode',i+1)
        group,params,output=registry.get(name,('',None,None))
        topic=family(name,code,group)
        sig=signature(name,summary,(params,output) if params else None)
        detail=summary
        if name=='decimal_round':
            detail='Scale 0..9. Modes: 0 truncate, 1 nearest ties away, 2 nearest ties to even, 3 floor. Invalid decimal, scale, mode or overflow traps.'
        if name=='sort_by': detail='Stable ascending sort. Use a literal scalar field name, not a variable or expression.'
        if topic=='effects':detail+=' Denied in authoring MCP.'
        rows.append((name,topic,sig,detail,EXAMPLES.get(name,''),ALIAS.get(name,'')))
    assert set(SPECIAL)|set(EXAMPLES)|set(ALIAS) <= {r[0] for r in rows}
    assert len({r[0] for r in rows})==len(entries) and set(FAMILIES)=={r[1] for r in rows}
    result={}
    core=(DIR/'spec/core.md').read_text()
    index=['# Find a topic','', 'Read only the sections you need with `resources/read`. Prefix: `apodexis://stdlib/`.','']
    compact=['# Apodexis · single-page reference',core.split('## Source',1)[1].split('## Validate')[0].strip(),
             '', 'Verify exact source and run representative inputs. Host calls denied in MCP. Uncaught traps include overflow, division by zero, indexing, capacity and resource exhaustion.',
             '', '## Builtins','', 'Notation: `(name positional_types) -> return_type`; labels like `scale:i64` describe positions, not named arguments. T, U, N and Row are placeholders. Existing functions take precedence over extension names.']
    for topic,title in FAMILIES.items():
        index.append('- `'+topic+'`: '+title)
        lines=['## '+topic,'',NOTES[topic],'','```text']
        for name,group,sig,detail,example,alias in rows:
            if group!=topic: continue
            hint=detail.partition('; ')[2].rstrip('.') if '; ' in detail else ''
            if name=='sort_by': hint='stable, literal field'
            if name=='decimal_round': hint='explicit mode'
            lines.append(sig+('  ; '+hint if hint and len(hint)<=66 else ''))
        lines+=['```']
        compact+=['']+[line.split('  ; ',1)[0] for line in lines if line.startswith('(')]
        examples=[ex for _,group,_,_,ex,_ in rows if group==topic and ex]
        lines+=['','Types and argument labels describe positions, not named arguments. Call with values as in the core guide.']
        if examples:lines+=['','Examples:','```text',*examples,'```']
        result[DIR/'stdlib'/(topic+'.md')]='\n'.join(lines)+'\n'
    index+=['','Workflows under `apodexis://guide/`:']
    for k,desc in GUIDES.items():
        index.append('- `'+k+'`: '+desc)
        assert (DIR/'guide'/(k+'.md')).stat().st_size
    index+=['','Exact spelling: `apodexis_lookup` with `name`. Search by goal: `apodexis_find` with `query` and optional `limit` (1..8). No model or host access. For full details read `apodexis://spec/language`, `apodexis://spec/types` or `apodexis://spec/stdlib`.']
    result[DIR/'spec/index.md']='\n'.join(index)+'\n'
    result[DIR/'spec/compact.md']='\n'.join(compact)+'\n'
    files=['spec/core','spec/index','spec/compact']+['stdlib/'+k for k in FAMILIES]+['guide/'+k for k in GUIDES]
    inc=['/* Generated by tools/sync_stdlib.py. Define APX_DOC and/or APX_PAGE before inclusion. */','#ifdef APX_DOC']
    for name,topic,sig,detail,example,alias in rows:
        values=(name,'apodexis://stdlib/'+topic,sig,detail,example,alias)
        inc.append('APX_DOC('+', '.join(json.dumps(v,ensure_ascii=False) for v in values)+')')
    inc+=['#endif','#ifdef APX_PAGE']+['APX_PAGE("apodexis://'+k+'", "resources/agent/'+k+'.md")' for k in files]+['#endif']
    result[ROOT/'compiler/apx_reference.inc']='\n'.join(inc)+'\n'
    return result,files
