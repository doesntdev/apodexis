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
    case '<=': signature('i64','i64'); return a <= b;
    case '>=': signature('i64','i64'); return a >= b;
    case '!=': return !builtin('=',args);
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
    case 'str_starts_with': signature('str','str'); return a.startsWith(b);
    case 'str_ends_with': signature('str','str'); return a.endsWith(b);
    case 'str_normalize':
      signature('str');
      return builtin('str_lower_ascii',[builtin('str_trim',[a]).replace(/[ \t\n\r\f\v]+/g,' ')]);
    case 'str_repeat':
      signature('str','i64');
      if (b < 0 || b > 4096 || a.length*b > 4096) problem('Repeat exceeds the demo limit.');
      return a.repeat(b);
    case 'str_replace': {
      signature('str','str','str');
      if (!b) problem('Expected a nonempty needle.');
      const pieces = a.split(b);
      if ((pieces.length-1)*args[2].length > 4096) problem('Replacement exceeds the demo limit.');
      return pieces.join(args[2]);
    }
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

// Token groups, not string replacement: quoted punctuation is always data.
const aliases = new Map(Object.entries({
  trim:'str_trim', lower:'str_lower_ascii', upper:'str_upper_ascii',
  split:'str_split', join:'str_join', normalize:'str_normalize', repeat:'str_repeat',
  starts_with:'str_starts_with', ends_with:'str_ends_with', replace:'str_replace'
}));
function endOf(parts, start) {
  const stack = [];
  for (let i=start; i<parts.length; i++) {
    const t = parts[i];
    if (t === '(' || t === '[') stack.push(t === '(' ? ')' : ']');
    else if ((t === ')' || t === ']') && stack.pop() !== t) problem('Unmatched closing bracket.');
    if (!stack.length) return i+1;
    if (stack.length > 40) problem('Browser depth limit reached.');
  }
  problem('Expected a complete expression.');
}
function statement(tokens, line, inline = false) {
  let [op, id] = tokens;
  const parts = tokens.slice(), body = [];
  parts.shift();
  if (!['A','R','L','S','?','E','L?','+=','-=','*='].includes(op))
    problem(`Line ${line}: unsupported statement. See the playground guide.`);
  if (inline && ['?','E','L?'].includes(op)) problem(`Line ${line}: expected one simple statement.`);
  if (!['A','R','?'].includes(op)) {
    if (!identifier.test(parts.shift() || '')) problem(`Line ${line}: expected a variable name.`);
  }
  const row = {op, id, parts, body, line};
  if (op === 'L?') {
    const rest = parts.splice(endOf(parts,0));
    const mode = rest.shift();
    if (!['else','none'].includes(mode) || rest.shift() !== 'R' || !rest.length)
      problem(`Line ${line}: use else R or none R in the browser.`);
    row.fallback = rest;
    row.mode = mode;
  } else if (op === 'E' || op === '?') {
    const rest = parts.splice(endOf(parts,0));
    if (rest.length) body.push(statement(rest,line,true));
  } else if (['+=','-=','*='].includes(op)) {
    row.op = 'S';
    row.parts = ['(',op[0],id,...parts,')'];
  }
  return row;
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
        if (op !== 'F') fail('Expected an F function or X test.');
        const equals = parts.indexOf('=');
        const signature = (equals < 0 ? parts : parts.slice(0,equals));
        const match = header.exec(`F ${id} ${signature.slice(2).join('')}`);
        if (!match) fail('Use a one-argument function like F main n:i64->i64 or an X test.');
        const [, name, param, input, output] = match;
        if (!identifier.test(param)) fail('Expected a parameter name.');
        functions.set(name, {param, input, output, body});
        if (equals >= 0) {
          if (equals === parts.length-1) fail('Missing function expression.');
          body.push(statement(['R',...parts.slice(equals+1)],n+1));
          return;
        }
      }
      stack.push(body);
    } else {
      const row = statement(parts,n+1);
      stack.at(-1).push(row);
      if ((op === '?' || op === 'E') && !row.body.length) stack.push(row.body);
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
    if (!fn) return bounded(builtin(aliases.get(name) ?? name, args));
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
  function guard(row, env, depth) {
    const [open, name, ...args] = row.parts;
    if (open !== '(' || args.pop() !== ')' || functions.has(name)) problem('Expected a supported guarded call.');
    if (row.mode === 'else' && name === 'parse_i64') {
      const s = type(evaluate(args,env,depth),'str');
      if (!/^-?\d+$/.test(s)) return undefined;
      return bounded(Number(s));
    }
    if (row.mode === 'none' && name === 'array_get') {
      const xs = evaluate(args.splice(0,endOf(args,0)),env,depth);
      if (!Array.isArray(xs)) problem('array_get needs a list.');
      const at = type(evaluate(args,env,depth),'i64');
      return xs[at];
    }
    problem('The demo guards parse_i64 with else or array_get with none.');
  }
  function collect(parts,env,depth) {
    const fold = parts[1] === 'fold';
    const seq = parts.slice(2,-1);
    const local = new Map(env);
    const take = () => seq.splice(0,endOf(seq,0));
    const fresh = name => {
      if (!identifier.test(name || '') || local.has(name)) problem('Use a fresh binding name.');
      return name;
    };
    let acc;
    if (fold) {
      acc = fresh(seq.shift());
      local.set(acc,evaluate(take(),local,depth));
    }
    const item = fresh(seq.shift());
    const xs = evaluate(take(),local,depth);
    if (!Array.isArray(xs)) problem('Expected a list.');
    let filter;
    if (seq[0] === '?') { seq.shift(); filter = take(); }
    if (seq.shift() !== ':' || endOf(seq,0) !== seq.length) problem('Use : followed by one expression.');
    const items = [];
    for (const x of xs) {
      step(depth);
      local.set(item,x);
      if (filter && !type(evaluate(filter,local,depth),'bool')) continue;
      const next = evaluate(seq,local,depth);
      if (fold) {
        if (!sameType(local.get(acc),next)) problem('Fold changed the accumulator type.');
        local.set(acc,next);
      } else {
        if (!kind(next)) problem('Use a scalar projection.');
        items.push(next);
      }
    }
    return fold ? local.get(acc) : bounded(items);
  }
  function execute(body, env, depth) {
    for (const row of body) {
      line = row.line;
      const {op, id, parts} = row;
      if (op === 'L?') {
        if (env.has(id)) problem('Use a fresh binding name.');
        const value = guard(row,env,depth);
        if (value === undefined) return evaluate(row.fallback,env,depth);
        env.set(id,value);
        continue;
      }
      if (op === 'R' && parts[0] === '[' && ['E','fold'].includes(parts[1]) && parts.includes(':')) {
        if (endOf(parts,0) !== parts.length) problem('Unexpected token after collection.');
        return collect(parts,env,depth);
      }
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
