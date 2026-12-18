"""Build the static site from the public language resources. See README.md."""
from html import escape
import json
from pathlib import Path
import re
import sys

import markdown

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
DOCS = ROOT / 'docs'
BASE = (HERE / 'base.html').read_text()
EXAMPLES = json.loads((HERE / 'examples.json').read_text())
PATHS = {
    'arrow':'M4 12h16m-6-6 6 6-6 6', 'book':'M12 6Q6 3 2 5v14q5-2 10 1 5-3 10-1V5q-4-2-10 1v14',
    'copy':'M9 9h12v12H9zM5 15H3V3h12v2', 'reset':'M3 10a9 9 0 1 1 1 7M3 4v6h6',
    'input':'M4 5h16v14H4zM7 9h.5m4 0h.5m4 0h.5M8 14h8', 'terminal':'m4 6 6 6-6 6m9 0h7',
    'moon':'M21 13A9 9 0 0 1 11 3a9 9 0 1 0 10 10',
    'sun':'M17 12a5 5 0 1 1-10 0 5 5 0 0 1 10 0M12 1v2m0 18v2M1 12h2m18 0h2M4 4l1.5 1.5m13 13L20 20M4 20l1.5-1.5m13-13L20 4',
    'shield':'M12 2 3 6v6q0 6 9 10 9-4 9-10V6zM8 12l3 3 5-6',
    'search':'M17 10a7 7 0 1 1-14 0 7 7 0 0 1 14 0m-2 5 6 6',
    'play':'M6 3v18l14-9z',
    'github':'M12 .8a11.5 11.5 0 0 0-3.64 22.41c.58.11.79-.25.79-.56v-2.14c-3.21.7-3.89-1.36-3.89-1.36-.52-1.34-1.28-1.69-1.28-1.69-1.05-.72.08-.7.08-.7 1.15.08 1.76 1.19 1.76 1.19 1.03 1.76 2.7 1.25 3.36.96.1-.75.4-1.25.73-1.54-2.56-.29-5.25-1.28-5.25-5.69 0-1.26.45-2.29 1.19-3.09-.12-.29-.51-1.46.11-3.05 0 0 .97-.31 3.17 1.18a11 11 0 0 1 5.76 0c2.2-1.49 3.17-1.18 3.17-1.18.62 1.59.23 2.76.11 3.05.74.8 1.19 1.83 1.19 3.09 0 4.42-2.7 5.39-5.27 5.68.41.36.78 1.06.78 2.14v3.15c0 .31.21.68.8.56A11.5 11.5 0 0 0 12 .8Z',
}


def icon(name):
    paint = 'fill="currentColor"' if name in ('play', 'github') else 'fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"'
    return f'<svg class="{name}" aria-hidden="true" viewBox="0 0 24 24" width="20" height="20" {paint}><path d="{PATHS[name]}"/></svg>'


MARK = '<img src="/favicon.svg?v=2" width="19" height="13" alt="">'


def render(template, **data):
    return re.sub(r'\{\{(\w+)\}\}', lambda m: data[m[1]] if m[1] in data else icon(m[1]), template)


def emit(filename, text):
    path = DOCS / filename
    if '--check' in sys.argv:
        if not path.exists() or path.read_text() != text:
            sys.exit(f'Regenerate {filename} with python3 tools/site/build.py')
    else:
        path.parent.mkdir(exist_ok=True, parents=True)
        path.write_text(text)


def page(path, title, description, body, extra=''):
    html = render(BASE, path=path, title=escape(title), description=escape(description),
                  body=body.rstrip(), extra=extra, active='aria-current="page"' if path.startswith('/spec/') else '')
    emit(path[1:] + ('index.html' if path.endswith('/') else ''), html)


def benchmark_copy():
    """Use measured values from the two public datasets, not a release estimate."""
    from statistics import median
    batch = json.loads((ROOT / 'benchmarks/config_batch/results.json').read_text())
    source = batch['protocol']['sources']
    tokens = {name: row['tokens'] for name, row in source.items()}
    times = {}
    for name in ('Apodexis', 'Python', 'Java'):
        rows = [r for r in batch['rows'] if r['name'] == name and r['count'] == 5100]
        assert sorted(r['round'] for r in rows) == list(range(9))
        times[name] = median(r['elapsed_ns'] for r in rows) / 1e6

    study = json.loads((ROOT / 'benchmarks/cross_language/results.json').read_text())
    cases = [row['id'] for row in study['protocol']['cases']]
    wins = 0
    for case in cases:
        elapsed = {}
        for name in ('Apodexis', 'Python', 'JavaScript'):
            runs = [r for r in study['samples'] if r['case'] == case
                    and r['language'] == name and r['kind'] == 'oneshot']
            assert sorted(r['round'] for r in runs) == list(range(9))
            elapsed[name] = median(r['elapsed_ns'] for r in runs)
        wins += elapsed['Apodexis'] < min(elapsed['Python'], elapsed['JavaScript'])
    assert wins == len(cases) == 9, 'Review the nine-task headline'
    fields = {'wins': str(wins), 'cases': str(len(cases))}
    for key, name in [('apx','Apodexis'), ('python','Python'), ('java','Java')]:
        fields[key + 'Time'] = f'{times[name]:.2f}'
        fields[key + 'Tokens'] = str(tokens[name])
        if name != 'Apodexis':
            assert tokens[name] > tokens['Apodexis'] and times[name] > times['Apodexis']
            fields[key + 'Saving'] = f"{100 * (1 - tokens['Apodexis']/tokens[name]):.1f}"
    return fields


def home():
    first = EXAMPLES[0]
    names = [x['name'] for x in EXAMPLES]
    files = '\n'.join(f'<button data-file="{name}" aria-pressed="{str(i==0).lower()}">{MARK}{name}.apx</button>' for i, name in enumerate(names))
    options = ''.join(f'<option value="{name}">{name}.apx</option>' for name in names)
    body = render((HERE / 'home.html').read_text(), files=files, options=options, mark=MARK, **benchmark_copy(),
                  source=escape(first['source']), inputValue=escape(json.dumps(first['input'], separators=(',', ':'))),
                  hint=escape(first['hint']), chapter=escape(first['chapter']),
                  examples=json.dumps(EXAMPLES, indent=2).replace('<', r'\u003c'))
    page('/', 'Apodexis — A language for humans & agents',
         'Try Apodexis in the browser. Write typed functions, test them in the same file and compile native Linux programs or reusable tools for AI agents.', body)


LABELS = {
    'basic': 'Operators and values', 'collections': 'Collections', 'text': 'Text',
    'math': 'Math and geometry', 'csv': 'CSV', 'dates': 'Dates and time',
    'binary': 'Bytes and encoding', 'formats': 'Data formats', 'archive': 'Archives',
    'stream': 'Streaming', 'effects': 'Host operations',
}
SYMBOLS = dict(zip('+ - * / % = != < <= > >= ! & | # @ .'.split(),
                   'add subtract multiply divide remainder equal unequal less le greater ge not and or length index field'.split()))


def library():
    catalog = json.loads((ROOT / 'resources/schemas/mcp-agent-catalog.v1.json').read_text())['builtins']
    by_name = {x['name']: x['summary'] for x in catalog}
    vocabulary = (ROOT / 'compiler/apx_vocabulary.h').read_text()
    aliases = {canonical: short for short, canonical in re.findall(r'\{"(\w+)", "(\w+)"\}', vocabulary)}
    assert len(aliases) == 10 and aliases.keys() <= by_name.keys()
    compact = (ROOT / 'resources/agent/spec/compact.md').read_text().split('## Builtins\n')[1]
    # Some catalog entries give only a second signature. Prefer the operation notes.
    notes_by_name = {
        'str_join': 'Join the strings with the separator between them. An empty list gives an empty string.',
        'str_starts_with': 'Test a byte-exact prefix. The empty prefix always matches.',
        'str_ends_with': 'Test a byte-exact suffix. The empty suffix always matches.',
        'str_is_ascii': 'True if every byte is below 128.',
    }
    for source in ('math', 'dates', 'binary'):
        for row in (DOCS / f'stdlib/{source}.md').read_text().splitlines():
            match = re.match(r'^\| \d+ \| `(\w+)` \| [^|]+ \| (.+) \|$', row)
            if match:
                notes_by_name[match[1]] = match[2].replace('`', '')
    listing, sections, search = [], [], []
    for group in compact.split('\n## ')[1:]:
        key, rest = group.split('\n', 1)
        label = LABELS[key]
        slug = f'library-{key}'
        notes, signatures, _ = rest.split('```')
        entries = []
        for sig in signatures.splitlines()[1:]:
            name = re.match(r'^\(([^ )]+)', sig)[1]
            anchor = 'fn-' + SYMBOLS.get(name, name)
            summary = by_name.pop(name)
            detail = summary.split('; ', 1)[-1] if ' -> ' in summary else summary
            detail = notes_by_name.get(name, detail)
            if name in aliases:
                detail = f'Short name: {aliases[name]}. ' + detail
            search.append([name, f'{slug}.html#{anchor}', label, sig + ' ' + detail])
            entries.append(f'<section class="entry" id="{anchor}"><h2><a href="#{anchor}">{escape(name)}</a></h2>'
                           f'<code>{escape(sig)}</code><p>{escape(detail)}</p></section>')
        listing.append(f'<li><a href="{slug}.html">{label}</a> <small>{len(entries)}</small></li>')
        sections.append((slug, 'Standard library', label, f'<p>{escape(notes.strip())}</p>\n' + '\n'.join(entries)))
    assert not by_name and len(catalog) == len(search)
    front = f"""<p>Browse all {len(search)} built-ins in the compiler catalog. Search for a name, operator or task using the search box.</p>
<h2 id="reading-signatures">Reading signatures</h2>
<p><code>(array_get [T] i64) -&gt; option T</code> takes a list and a zero-based index. It returns a value of the element type if one exists. For example, <code>(array_get [10 20] 1)</code> produces <code>(some 20)</code>.</p>
<p>Letters such as <code>T</code> and <code>U</code> stand for concrete types. <code>N</code> is a matching numeric type and <code>Row</code> a record. A label such as <code>start:i64</code> explains an argument position. Supply the value, not the label. These are signatures, not literal calls.</p>
<h2 id="categories">Categories</h2>
<ul class="categories">{''.join(listing)}</ul>
<p>For failure conditions and detailed behavior, see the <a href="https://github.com/doesntdev/apodexis/blob/main/resources/stdlib.md">full operation contracts</a>. Host calls require separate <a href="effects.html">permissions</a>.</p>"""
    return [('library', 'Reference', 'Standard library', front)] + sections, search


def chapter(source):
    def insert(match):
        name = match[1]
        example = next(x for x in EXAMPLES if x['name'] == name)
        return f'```apx\n{example["source"]}```\n\n[Open {name}.apx in the playground →](/?example={name}#playground)'
    source = re.sub(r'^@(\w+)$', insert, source, flags=re.M)
    html = markdown.markdown(source, extensions=['fenced_code', 'tables', 'toc'])
    labels = {'sh':'Terminal', 'apx':'Apodexis', 'text':'Notation', 'json':'JSON'}
    def block(match):
        name = 'code-' + str(match.start())
        return (f'<div class="codebox"><div>{labels[match[1]]}<button class="icon" data-copy="{name}" '
                f'aria-label="Copy code">{icon("copy")}</button></div><pre id="{name}"><code>{match[2]}</code></pre></div>')
    html = re.sub(r'<pre><code class="language-(\w+)">(.*?)</code></pre>', block, html, flags=re.S)
    return html.replace('<table>', '<div class="table" tabindex="0"><table>').replace('</table>', '</table></div>')


def href(slug):
    return '/spec/' if slug == 'index' else f'/spec/{slug}.html'


def plain(html):
    from html import unescape
    return ' '.join(unescape(re.sub('<[^>]+>', ' ', html)).split())


def handbook():
    pages = []
    for part in re.split(r'^# ', (HERE / 'guide.md').read_text(), flags=re.M)[1:]:
        head, body = part.split('\n', 1)
        slug, group, title = head.split(' | ')
        pages.append((slug, group, title, chapter(body)))
    lib, search = library()
    pages.extend(lib)
    sidebar = (HERE / 'sidebar.html').read_text()
    for i, (slug, group, title, html) in enumerate(pages):
        path = href(slug)
        intro = plain(html.split('</p>', 1)[0])
        headings = re.findall(r'<h2 id="(.*?)">(.*?)</h2>', html)
        sections = ''.join(f'<a href="#{key}">{text}</a>' for key, text in headings)
        search.append([title, path, group, plain(html) if not slug.startswith('library-') else intro])
        nav, prev = [], ''
        for file, section, text, _ in pages:
            if section != prev:
                nav.append(f'<strong>{section}</strong>')
                prev = section
            active = ' aria-current="page"' if file == slug else ''
            nav.append(f'<a{active} href="{href(file)}">{escape(text)}</a>')
        pager = []
        for j, label in [(i-1, '← Previous'), (i+1, 'Next →')]:
            if 0 <= j < len(pages):
                pager.append(f'<a href="{href(pages[j][0])}"><small>{label}</small>{escape(pages[j][2])}</a>')
            else:
                pager.append('<span></span>')
        crumb = '<a href="/spec/">Language spec</a>' if slug != 'index' else '<a href="/">Apodexis</a>'
        if slug.startswith('library-'):
            crumb += ' / <a href="library.html">Standard library</a>'
        else:
            crumb += ' / ' + group
        content = render(sidebar, navigation='\n'.join(nav), crumb=crumb, heading=escape(title), article=html,
                         sections=('<strong>On this page</strong>'+sections if sections else ''), pager=''.join(pager))
        page(path, f'{title} · Apodexis', intro, content,
             '<link rel="stylesheet" href="/guide.css">\n<script defer src="/guide.js?v=3"></script>')
    emit('spec/search.json', json.dumps(search, ensure_ascii=False, indent=1) + '\n')
    paths = ['/'] + [href(x[0]) for x in pages]
    urls = '\n'.join(f'<url><loc>https://apodexis.dev{p}</loc></url>' for p in paths)
    emit('sitemap.xml', f'<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n{urls}\n</urlset>\n')
    print(f'{len(pages)} reference pages, {len(search)-len(pages)} indexed built-ins')


if __name__ == '__main__':
    home()
    handbook()
