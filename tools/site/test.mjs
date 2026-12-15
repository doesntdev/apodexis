// Run with Node 22+ from the repository root. No dependencies.
import { strict as assert } from 'node:assert';
import { readFileSync } from 'node:fs';
import { preview } from '../../docs/demo.mjs';

const examples = JSON.parse(readFileSync('tools/site/examples.json', 'utf8'));
for (const {name, source, input, expected} of examples) {
  const result = preview(source, JSON.stringify(input));
  assert.deepEqual(result.value, expected, name);
  assert.ok(result.tests > 0, name);
}
const greeting = examples[0].source;
assert.equal(preview(greeting, '"Zoe"').value, 'Hello, Zoe!');
assert.equal(preview(greeting.replaceAll('Hello', 'Goodbye'), '"Zoe"').value, 'Goodbye, Zoe!');
assert.throws(() => preview(greeting.replace('Hello', 'Bad'), '"a"'), /assertion/i);
assert.throws(() => preview(greeting, '4'), /str/);
assert.throws(() => preview(greeting, 'Ada'), /JSON/);
const run = expr => preview(`M a\nF main n:i64->i64\n  R ${expr}`, '1').value;
assert.equal(run('(+ n (* 3 2))'), 7);
assert.throws(() => run('(+ n 9007199254740991)'), /safe/i);
assert.throws(() => run('(+ n "2")'));
assert.throws(() => run('(main n)'), /limit/i);
assert.throws(() => run('(constructor n)'));
assert.throws(() => run('(fs_read "test")'));
assert.throws(() => run('n 3'));
assert.throws(() => preview('M broken\nF main x:i64->i64\n  ? true\n  R 1','1'), /block/i);
assert.throws(() => preview('M broken\nF main x:i64->i64\n  L x 0\n  R x','1'), /exists/);
assert.throws(() => preview('M broken\nF main x:i64->i64\n  S x "bad"\n  R x','1'), /type/);
assert.throws(() => preview('M broken\nF main n:i64->i64\n  R n\nX bad\n  A (= [1] ["1"])','1'), /same type/);
assert.throws(() => preview('M broken\nF main n:i64->i64\n  R n\nX bad\n  \tA true','1'), /Indent/);
assert.throws(() => preview('M broken\nF main 2:str->str\n  R "oops"','"a"'), /name/);
assert.equal(preview(greeting, '"; Ada"').value,'Hello, ; Ada!');
assert.throws(() => run('(+ '.repeat(220)+'2'));
console.log(`${examples.length} examples + edit, error, type and resource checks passed`);
