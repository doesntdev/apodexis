import { preview } from './demo.mjs?v=3';

const get = id => document.getElementById(id);
const source = get('source'), input = get('input'), colors = get('colors'), gutter = get('gutter');
const output = get('output'), result = get('result');
const examples = new Map(JSON.parse(get('examples').textContent).map(x => [x.name, x]));
const [defaultExample] = examples.keys();
const drafts = new Map();
let current;

function sync() {
  colors.scrollTop = gutter.scrollTop = source.scrollTop;
  colors.scrollLeft = source.scrollLeft;
}
function highlight() {
  const code = source.value;
  gutter.textContent = code.split('\n').map((_, i) => i+1).join('\n') + '\n';
  const nodes = document.createDocumentFragment();
  const tokens = /"(?:[^"\\]|\\.)*"|;.*|\b(?:str|i64|bool)\b|\b(?:[MFELRSXA]|fold|else|none)\b|\?|[+*-]=|\b\d+\b|(?<=[( ])\w+(?= )|\w+|[^\w]/g;
  for (const match of code.matchAll(tokens)) {
    const word = match[0];
    const style = word.startsWith('"') ? 'string' : word.startsWith(';') ? 'comment'
      : /^(?:[MFELRSXA?]|fold|else|none|[+*-]=)$/.test(word) ? 'key' : /^(str|i64|bool)$/.test(word) ? 'type'
      : /^\d+$/.test(word) ? 'number' : code[match.index-1] === '(' || code.slice(Math.max(0,match.index-2),match.index) === 'F ' ? 'fn' : '';
    if (!style) nodes.append(word);
    else {
      const span = document.createElement('span');
      span.className = style;
      span.textContent = word;
      nodes.append(span);
    }
  }
  nodes.append('\n');
  colors.replaceChildren(nodes);
  sync();
}
function run() {
  try {
    const { value, tests } = preview(source.value, input.value);
    output.textContent = JSON.stringify(value);
    result.className = 'success';
    result.textContent = tests ? `✓ ${tests} test${tests === 1 ? '' : 's'} passed` : '✓ Ran without tests';
  } catch (error) {
    output.textContent = error.message;
    result.className = 'failure';
    result.textContent = 'Could not run';
  }
}
function show(name) {
  if (!examples.has(name)) name = defaultExample;
  current = name;
  const example = examples.get(name);
  const draft = drafts.get(name);
  get('pick').value = name;
  get('tip').textContent = example.hint;
  get('lesson').href = `/spec/${example.chapter}.html`;
  for (const tab of document.querySelectorAll('[data-file]')) {
    tab.setAttribute('aria-pressed', tab.dataset.file === name);
    if (tab.dataset.file === name) {
      const parent = tab.parentElement;
      const edge = tab.offsetLeft + tab.offsetWidth;
      if (tab.offsetLeft < parent.scrollLeft) parent.scrollLeft = tab.offsetLeft;
      else if (edge > parent.scrollLeft + parent.clientWidth) parent.scrollLeft = edge - parent.clientWidth;
    }
  }
  source.value = draft?.source ?? example.source;
  input.value = draft?.input ?? JSON.stringify(example.input);
  source.scrollTop = source.scrollLeft = input.scrollTop = 0;
  highlight();
  run();
}
function choose(name) {
  history.replaceState(null, '', `/?example=${name}#playground`);
  show(name);
}
get('pick').onchange = event => choose(event.target.value);
for (const tab of document.querySelectorAll('[data-file]')) tab.onclick = () => choose(tab.dataset.file);
get('run').onclick = run;
get('reset').onclick = () => { drafts.delete(current); show(current); };
source.onscroll = sync;
for (const field of [source, input]) {
  field.oninput = () => {
    drafts.set(current, { source:source.value, input:input.value });
    if (field === source) highlight();
    output.textContent = 'Run to see your changes.';
    result.textContent = '';
  };
  field.onkeydown = event => {
    if (event.key === 'Enter' && (event.metaKey || event.ctrlKey)) { event.preventDefault(); run(); }
  };
}
function load() { show(new URLSearchParams(location.search).get('example')); }
window.addEventListener('popstate', load);
load();
