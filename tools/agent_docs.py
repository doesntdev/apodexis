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
# Decision rules are shared by compact and topic views. Signatures alone omit
# units, failure cases and the meaning of numeric selectors.
ROUNDING = 'Modes: 0 truncate, 1 nearest ties away, 2 nearest ties to even, 3 floor.'
RULES = {
    'basic': 'N=i64 or f64 of matching type. Boolean operands are eager.',
    'collections': 'Sort: stable ascending, literal field for sort_by. unique keeps first occurrences. group_by keeps row order. index_by/map_finish reject duplicate keys. filter needs a named predicate.',
    'text': 'str_char, str_slice, str_find use Unicode scalar positions; # and padding use UTF-8 bytes. regex_search: byte offset or -1. ASCII case/space. Empty split delimiters trap.',
    'math': 'Decimal strings: scale 0..9. '+ROUNDING+' Exact arithmetic requires representable inputs. Overflow traps. Multiply/divide truncate. Radians, row-major matrices, xyzw quaternions.',
    'csv': 'Rectangular; quoted newlines, doubled quotes. Decode with flat struct name; exact headers once each, any order.',
    'dates': 'Gregorian YYYY-MM-DD, days since 1970-01-01. Month shifts clamp to month end. Unix seconds, Z or offset up to ±14:00.',
    'binary': 'Bytes 0..255. Padded Base64 with zero spare bits. hex_decode needs lowercase. Pack floats as arrays. JSON fragments must be valid or trap.',
    'formats': 'Pass types unquoted. json_decode_fields ignores extras. JSON Pointer: ~ becomes ~0, / becomes ~1. Decode selected JSON text. XML subset; flat YAML maps.',
    'archive': 'In memory only; single gzip member, safe relative ZIP names. 8 MiB and expansion limits.',
    'stream': 'UTF-8 LF/CRLF: item 0 is next carry, then complete records. Flush final=true. CSV keeps quoted newlines.',
    'effects': 'Streams: build --cli or --server (loopback TCP), [str] to i64. Otherwise cli_read returns err, writers 77. asset_read needs --server --asset-root. Other host calls need operator grants.',
}
EXTRA = {
    'basic': 'Checked indexing and builder capacity trap.',
    'collections': 'Scalar keys: i64, finite f64, bool, str (UTF-8 byte order). Group and index fields must be strings. Map keys enumerate sorted.',
    'text': 'Regex supports ^ $ . ASCII classes/ranges and ? * +, no alternation or groups. Match covers all input. str_format substitutes {} and escapes {{ }}. Empty replacement needles trap.',
    'math': 'Canonical signed decimals; scaled result must fit i64. Invalid scale, domain or empty statistics trap. Statistics: 1..4096 items, population unless sample specified. Spatial: finite f64, right handed. Invalid shapes, domains or nonfinite results trap.',
    'csv': 'Comma delimiter, LF/CRLF. csv_encode emits LF without trailing newline. Cells: str, i64, f64, bool (true/false); no trimming.',
    'dates': 'Years 0001..9999. Strict YYYY-MM-DDTHH:MM:SSZ or ±HH:MM. Format UTC. No leap seconds, fractions or local timezone. ISO durations use whole seconds.',
    'binary': 'Pack/unpack le/be: i32/i64, u16/u32, finite IEEE f32/f64. Out-of-range fields trap. Hex has even length. Hashing invalid bytes traps. sha256_join hashes raw concatenation. NUL is valid UTF-8.',
    'formats': 'json_decode requires exact fields; projection still requires declared fields recursively. XML returns a tree with name, attributes, text, children; no DTD.',
    'archive': 'Create one named ZIP entry; read multiple. Never extract to disk.',
    'stream': '1 MiB carry, 8 MiB combined, at most 100000 records.',
    'effects': 'Authoring MCP and source tests deny host access. See apodexis://guide/effects for CLI/serving distinctions.',
}
# These compiler intrinsics have no monomorphic registry signature.
SPECIAL = {
    **{n:'N N -> N' for n in '+ - * /'.split()}, '%':'i64 i64 -> i64',
    **{n:'N N -> bool' for n in '< <= > >='.split()}, '=':'T T -> bool', '!=':'T T -> bool',
    '!':'bool -> bool', '&':'bool bool -> bool', '|':'bool bool -> bool', 'cat':'str str -> str',
    '#':'array_map_or_str -> i64', '@':'[T] i64 -> T', '.':'Row field -> field_type',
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
    '#':'string byte length size',
    'buf':'builders allocate buffer capacity', 'array_get':'arrays access lookup index safe',
    'group_by':'group records by field partition bucket categorize', 'index_by':'index records by key dictionary lookup',
    'sort_by':'sort records by field order rank', 'unique':'remove duplicates duplicate deduplicate distinct dedup dedupe repeated eliminate drop array list',
    'map_get':'lookup map key fetch', 'map_put':'insert update dictionary key', 'filter':'select rows predicate keep',
    'decimal_round':'money cents financial bankers rounding half even', 'decimal_total':'sum money currency total',
    'str_normalize':'clean normalize whitespace lowercase spaces', 'str_join':'join strings separator concatenate',
    'sha256_text':'hash text string checksum digest', 'sha256':'hash bytes checksum digest',
    'csv_parse':'parse csv read spreadsheet', 'csv_decode':'typed csv rows convert schema',
    'date_add_months':'calendar months clamp', 'timestamp_parse':'parse iso utc time offset',
    'archive_zip_list':'list zip filenames', 'archive_gzip_decode':'decompress gunzip inflate',
    'stream_lines':'stream split lines chunk', 'stream_csv_records':'chunked quoted csv lines stream split',
    'str_starts_with':'string prefix begins', 'str_ends_with':'string suffix ends',
    'str_lower_ascii':'case insensitive lowercase', 'str_upper_ascii':'uppercase capitals',
    'str_trim':'strip whitespace spaces string', 'str_contains':'substring string includes',
    'map_remove':'delete key dictionary erase', 'map_has':'dictionary key exists',
    'asset_read':'static assets public snapshot resource binary',
    'cli_read':'stdin standard input console bytes binary', 'cli_write':'stdout standard output console bytes binary',
    'cli_print':'stdout standard output console text write string', 'cli_error':'stderr standard print text diagnostics write',
    'fs_read':'file disk path load', 'fs_write':'file disk path save', 'fs_read_chunk':'file offset block incremental incrementally',
    'text_to_bytes':'encode utf utf8 string', 'bytes_to_text':'decode utf utf8 string',
    'quat_rotate':'vector quaternion', 'quat_from_to':'rotation between vectors direction quaternion',
    'mat_transpose':'matrix', 'mat_mul':'multiply matrix matrices', 'mat_inverse':'invert matrix',
    'json_decode':'convert typed records parse deserialize schema', 'json_encode':'serialize stringify',
    'json_pointer':'query nested json path select', 'sqlite_query':'database sql select',
    'regex_search':'pattern search match position', 'str_split':'tokenize delimiter string',
}


# Targets are registry names, not hand-written paths. Keep navigation out of search scoring.
RELATED = {
    ('json_pointer','json_pointer_get','json_pointer_exists','json_members'): ('str_starts_with','str_split'),
    ('csv_parse','csv_decode','csv_select','table_decode'): ('sort_by','group_by'),
    ('stream_lines',): ('str_normalize','str_split'),
    ('stream_csv_records',): ('csv_parse','csv_decode'),
    ('cli_read',): ('bytes_to_text','bytes_slice'),
    ('fs_read_chunk',): ('stream_lines','stream_csv_records'),
    ('cli_write',): ('text_to_bytes','bytes_join'),
    ('bytes_to_text',): ('stream_lines','stream_csv_records'),
    ('str_starts_with','str_split'): ('json_pointer','json_pointer_get'),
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
            detail='Scale 0..9. '+ROUNDING+' Invalid decimal, scale, mode or overflow traps.'
        if name=='sort_by': detail='Stable ascending sort. Use a literal scalar field name, not a variable or expression.'
        if topic=='effects':detail+=' Denied in authoring MCP.'
        rows.append((name,topic,sig,detail,EXAMPLES.get(name,''),ALIAS.get(name,'')))
    assert set(SPECIAL)|set(EXAMPLES)|set(ALIAS) <= {r[0] for r in rows}
    assert len({r[0] for r in rows})==len(entries) and set(FAMILIES)=={r[1] for r in rows}
    topics={name:topic for name,topic,*_ in rows}
    links={}
    for sources,targets in RELATED.items():
        dest=topics[targets[0]]
        assert all(topics[t]==dest for t in targets)
        for source in sources:
            assert topics[source]!=dest and source not in links
            links[source]=' See apodexis://stdlib/'+dest+' for '+', '.join(targets)+'.'
    result={}
    core=(DIR/'spec/core.md').read_text()
    index=['# Find a topic','', 'Read only the sections you need with `resources/read`. Prefix: `apodexis://stdlib/`.','']
    compact=['# Apodexis · single-page reference',core.split('## Source',1)[1].split('## Validate')[0].strip(),
             '', 'Verify exact source and run representative inputs. Host calls denied in MCP. Uncaught traps include overflow, division by zero, indexing, capacity and resource exhaustion.',
             '', '## Builtins','', 'Notation: `(name positional_types) -> return_type`; labels like `scale:i64` describe positions, not named arguments. T, U, N and Row are placeholders. Existing functions take precedence over extension names.']
    for topic,title in FAMILIES.items():
        index.append('- `'+topic+'`: '+title)
        lines=['## '+topic,'',RULES[topic]+' '+EXTRA[topic],'','```text']
        compact.extend(['','## '+topic, RULES[topic], '```text'])
        for name,group,sig,detail,example,alias in rows:
            if group!=topic: continue
            hint=detail.partition('; ')[2].rstrip('.') if '; ' in detail else ''
            if name=='sort_by': hint='stable, literal field'
            if name=='decimal_round': hint='explicit mode'
            compact.append(sig)
            lines.append(sig+('  ; '+hint if hint and len(hint)<=66 and hint not in ('radians for angular operations; finite result required','finite result required') else ''))
        lines+=['```']
        compact.append('```')
        examples=[ex for _,group,_,_,ex,_ in rows if group==topic and ex]
        lines+=['','Types and argument labels describe positions, not named arguments. Call with values as in the core guide.']
        if examples:lines+=['','Examples:','```text',*examples,'```']
        for sources in RELATED:
            names=[s for s in sources if topics[s]==topic]
            if names:lines+=['',', '.join(names)+':'+links[names[0]]]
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
        values=(name,'apodexis://stdlib/'+topic,sig,detail,example,alias,links.get(name,''))
        inc.append('APX_DOC('+', '.join(json.dumps(v,ensure_ascii=False) for v in values)+')')
    inc+=['#endif','#ifdef APX_PAGE']+['APX_PAGE("apodexis://'+k+'", "resources/agent/'+k+'.md")' for k in files]+['#endif']
    result[ROOT/'compiler/apx_reference.inc']='\n'.join(inc)+'\n'
    return result,files
