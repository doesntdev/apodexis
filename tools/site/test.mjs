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
// The opening example doubles only positive values, in input order.
const opening = examples[0].source;
assert.deepEqual(preview(opening, '[-2,0,3,1]').value, [6,2]);
assert.deepEqual(preview(opening, '[]').value, []);
const greeting = examples.find(x => x.name === 'hello').source;
assert.throws(() => preview('M a\nT main n:i64->i64 = n','2'), /function/);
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
const compact = (header, body, input) => preview(`M example\nF main ${header}\n  ${body}`,JSON.stringify(input)).value;
assert.deepEqual(compact('xs:[i64]->[i64]', 'R [E n xs ? (> n 0) : (* n 2)]',[-1,0,2]),[4]);
assert.deepEqual(compact('xs:[i64]->[i64]', 'R [E n xs : n]',[]),[]);
assert.equal(compact('xs:[i64]->i64','R [fold a 1 x xs : (* a x)]',[]),1);
assert.equal(compact('xs:[i64]->i64','L t 0\n  E x xs += t x\n  R t',[1,2,3]),6);
assert.equal(compact('x:str->i64','L? n (parse_i64 x) else R 8\n  R n','no'),8);
assert.equal(compact('xs:[i64]->i64','L? n (array_get xs 0) none R 9\n  R n',[]),9);
assert.equal(compact('s:str->str','R (join (split (lower (trim s)) " ") "-")',' C D '),'c-d');
assert.equal(preview('M a\nF trim s:str->str = s\nF main s:str->str = (trim s)','" a "').value,' a ');
assert.equal(preview('M a\nF main s:str->str = (cat s ";a") ; trailing','"b"').value,'b;a');
assert.throws(() => compact('n:i64->i64','? true R n R 42',2));
assert.throws(() => compact('xs:[i64]->i64','R [fold n 0 x xs : true]',[1]));
assert.throws(() => compact('xs:[i64]->[i64]','R [E x xs ? 1 : x]',[2]));
assert.throws(() => compact('xs:[i64]->[i64]','R [E x xs : (* x x)]',[100000000]));
assert.throws(() => compact('xs:[i64]->[i64]','R [E xs xs : 1]',[1]));
assert.throws(() => compact('xs:[i64]->[i64]','R [E x xs : x] 2',[]));
assert.throws(() => compact('s:str->str','R (repeat s 9007199254740991)','a'));
assert.throws(() => compact('s:str->str','R (replace s "a" (repeat "b" 3000))','aa'));
assert.throws(() => compact('s:str->i64','L? n (parse_i64 s) else R 0\n  R n','9007199254740992'),/safe/);
console.log(`${examples.length} examples + edit, error, type and resource checks passed`);
