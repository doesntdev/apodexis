// A deliberately small teaching interpreter. No eval, host effects or network.
const identifier = /^[A-Za-z_][a-zA-Z0-9_]*$/;
const header = /^F (\w+) (\w+):(i64|str|bool|\[(?:i64|str)\])->(i64|str|bool|\[(?:i64|str)\])$/;
const problem = message => { throw new Error(message); };
const tokens = /"(?:[^"\\]|\\.)*"|;.*|[^\s()[\]";]+|\S/g;
const kind = value => typeof value === 'string' ? 'str' : typeof value === 'boolean' ? 'bool'
  : Number.isSafeInteger(value) ? 'i64' : null;

function sameType(a, b) {
  if (Array.isArray(a) && Array.isArray(b)) return !a.length || !b.length || kind(a[0]) === kind(b[0]);
  return kind(a) !== null && kind(a) === kind(b);
}
function type(value, expected) {
  const ok = expected.startsWith('[')
    ? Array.isArray(value) && value.every(x => kind(x) === expected.slice(1, -1))
    : kind(value) === expected;
  if (!ok) problem(`Expected ${expected}. Use JSON strings in double quotes and safe integers.`);
  return value;
}
function bounded(value) {
  if (typeof value === 'number' && !Number.isSafeInteger(value)) problem('Outside the safe integer range of the demo.');
  if (typeof value === 'string' && !value.isWellFormed()) problem('Use a valid Unicode string.');
  if (Array.isArray(value) && (value.length > 256 || value.some(x => !kind(x) || kind(x) !== kind(value[0]))))
    problem('Use a flat array of up to 256 values of one type.');
  if (JSON.stringify(value).length > 4096) problem('Value too large for the demo.');
  return value;
}
function builtin(name, args) {
  const [a, b] = args;
  function signature(...types) {
    if (args.length !== types.length) problem(`${name} needs ${types.length} arguments.`);
    types.forEach((t, i) => type(args[i], t));
  }
  switch (name) {
    case '+': signature('i64','i64'); return a + b;
    case '-': signature('i64','i64'); return a - b;
    case '*': signature('i64','i64'); return a * b;
    case '>': signature('i64','i64'); return a > b;
    case '<': signature('i64','i64'); return a < b;
    case '=':
      if (args.length !== 2 || !sameType(a, b)) problem('Compare two values of the same type.');
      return JSON.stringify(a) === JSON.stringify(b);
    case 'sort': signature('[i64]'); return [...a].sort((x,y) => x-y);
    case 'unique': signature('[i64]'); return [...new Set(a)];
    case 'cat': signature('str','str'); return a + b;
    case 'str_trim': signature('str'); return a.replace(/^[ \t\n\r\f\v]+|[ \t\n\r\f\v]+$/g, '');
    case 'str_lower_ascii': signature('str'); return a.replace(/[A-Z]/g, x => x.toLowerCase());
    case 'str_upper_ascii': signature('str'); return a.replace(/[a-z]/g, x => x.toUpperCase());
    case 'str_split':
      signature('str','str');
      if (!b) problem('Use a nonempty separator in the demo.');
      return a.split(b, 257);
    case 'str_join':
      signature('[str]','str');
      if ((a.length - 1) * b.length > 4096) problem('Value too large for the demo.');
      return a.join(b);
    default: problem(`${name} isn’t in the browser subset. Try the native compiler.`);
  }
}

function parse(source) {
  const functions = new Map(), tests = new Map(), stack = [];
  let module = false;
  source.split('\n').forEach((line, n) => {
    const parts = line.match(tokens) || [];
    if (parts.at(-1)?.startsWith(';')) parts.pop();
    if (!parts.length) return;
    const fail = msg => problem(`Line ${n+1}: ${msg}`);
    const depth = line.search(/\S/) / 2;
    if (/^\s*\t/.test(line) || !Number.isInteger(depth) || depth > stack.length || depth > 12)
      fail('Indent each block by two spaces.');
    stack.length = depth;
    const [op, id] = parts, body = [];
    if (!module) {
      if (depth || op !== 'M' || parts.length !== 2 || !identifier.test(id)) fail('Start with M and a module name.');
      module = true;
    } else if (!depth) {
      if (!identifier.test(id || '') || tests.has(id) || functions.has(id)) fail('Expected a new declaration name.');
      if (op === 'X' && parts.length === 2) tests.set(id, body);
      else {
        const match = header.exec(line.split(';')[0].trim());
        if (!match) fail('Use a one-argument function like F main n:i64->i64 or an X test.');
        const [, name, param, input, output] = match;
        if (!identifier.test(param)) fail('Expected a parameter name.');
        functions.set(name, {param, input, output, body});
      }
      stack.push(body);
    } else {
      if (!['A','R','L','S','?','E'].includes(op)) fail('This demo supports L, S, R, ?, E and A.');
      const binding = ['L','S','E'].includes(op);
      if (binding && !identifier.test(id || '')) fail('Expected a variable name.');
      stack.at(-1).push({op, id, parts:parts.slice(binding ? 2 : 1), body, line:n+1});
      if (op === '?' || op === 'E') stack.push(body);
    }
  });
  return {functions, tests};
}

export function preview(source, input) {
  if (source.length > 4096 || input.length > 2048) problem('Browser limit: 4096 source and 2048 input characters.');
  const {functions, tests} = parse(source);
  let remaining = 4000, line = 0, assertions = 0;
  function step(depth) {
    if (--remaining < 0 || depth > 40) problem('Browser step or depth limit reached.');
  }
  function call(name, args, depth) {
    step(depth);
    const fn = functions.get(name);
    if (!fn) return bounded(builtin(name, args));
    if (args.length !== 1) problem(`${name} needs one argument.`);
    const env = new Map([[fn.param, type(args[0], fn.input)]]);
    const saved = line, value = execute(fn.body, env, depth+1);
    if (value === undefined) problem(`${name} didn’t return. Add an R statement.`);
    type(value, fn.output);
    line = saved;
    return value;
  }
  function evaluate(parts, env, depth) {
    let pos = 0;
    function read(level) {
      step(level);
      const token = parts[pos++];
      if (!token) problem('Expected an expression.');
      if (token === '(' || token === '[') {
        const close = token === '(' ? ')' : ']';
        const fn = token === '(' ? parts[pos++] : null, args = [];
        while (parts[pos] !== close) {
          const arg = read(level+1);
          if (token === '[' && !kind(arg)) problem('Only flat lists in this demo.');
          args.push(arg);
        }
        pos++;
        return token === '(' ? call(fn, args, level+1) : bounded(args);
      }
      if (token.startsWith('"')) return bounded(JSON.parse(token));
      if (/^-?\d+$/.test(token)) return bounded(Number(token));
      if (token === 'true' || token === 'false') return token === 'true';
      if (!env.has(token)) problem(`Unknown value: ${token}.`);
      return env.get(token);
    }
    const result = read(depth);
    if (pos !== parts.length) problem('Unexpected token. Use one expression per statement.');
    return result;
  }
  function execute(body, env, depth) {
    for (const row of body) {
      line = row.line;
      const {op, id, parts} = row;
      const value = evaluate(parts, env, depth);
      if (op === 'R') return value;
      if (op === 'A') {
        assertions++;
        if (!type(value,'bool')) problem('Assertion failed. Check the expected value.');
      } else if (op === 'L' || op === 'S') {
        if (op === 'L' && env.has(id)) problem(`${id} already exists. Use S to update it.`);
        if (op === 'S' && (!env.has(id) || !sameType(env.get(id), value))) problem(`Check the name and type of ${id}.`);
        env.set(id, value);
      } else {
        if (!row.body.length) problem('Expected an indented block.');
        if (op === 'E' && (!Array.isArray(value) || env.has(id))) problem('E needs a new name and an array.');
        const items = op === 'E' ? value : type(value,'bool') ? [true] : [];
        for (const item of items) {
          const local = new Map(env);
          if (op === 'E') local.set(id, item);
          const result = execute(row.body, local, depth+1);
          if (result !== undefined) return result;
          for (const key of env.keys()) env.set(key,local.get(key));
        }
      }
    }
  }
  if (!functions.has('main')) problem('Define F main with one typed input.');
  let data;
  try { data = JSON.parse(input); } catch { problem('Enter valid JSON. Put quotes around text.'); }
  type(data, functions.get('main').input);
  try {
    const value = call('main', [bounded(data)], 0);
    for (const [name, body] of tests) {
      const before = assertions;
      if (execute(body,new Map(),0) !== undefined || assertions === before) problem(`Test ${name} needs an assertion.`);
    }
    return {value, tests:tests.size};
  } catch (error) { problem(line ? `Line ${line}: ${error.message}` : error.message); }
}
