import assert from 'node:assert/strict';
import { nativeAnswers } from '../native.js';
import { run } from '../solve.js';
import { diffPatch } from './kit/baselines/makefun-diff/vendor/makefun-diff/index.js';

let checks = 0, accelerated = 0, general = 0;
function equal(old, fresh) {
  const input = {old, new:fresh};
  const expected = diffPatch(input);
  const raw = Buffer.from(JSON.stringify([{id:'case', input}]));
  const answer = nativeAnswers(raw);
  if (answer === null) {
    assert.equal(run(input), expected);
    general++;
  } else {
    assert.deepEqual(JSON.parse(answer.toString()), [expected]);
    accelerated++;
  }
  checks++;
}

const texts = [''];
for (let n = 1; n <= 6; n++) {
  for (let mask = 0; mask < 2**n; mask++) {
    const text = Array.from({length:n}, (_,i) => mask & (1<<i) ? 'A' : 'B').join('\n');
    texts.push(text,text+'\n');
  }
}
for (const a of texts) for (const b of texts) equal(a,b);

let state = 846213;
const random = () => ((state = (Math.imul(state,1664525)+1013904223) >>> 0) / 2**32);
const repeated = ['', '}', '\r', ',', 'á', '👋', 'end', '\0', ' ', ']'];
const pick = xs => xs[Math.floor(random()*xs.length)];
for (let i = 0; i < 2500; i++) {
  const length = Math.floor(random()*100);
  const old = Array.from({length}, (_,k) => random() < 0.65 ? 'L'+k : pick(repeated));
  const fresh = old.slice();
  for (let edits = 1 + Math.floor(random()*18); edits > 0; edits--) {
    const pos = Math.floor(random()*(fresh.length+1)), which = random();
    if (which < .22) fresh.splice(pos,1+Math.floor(random()*4));
    else if (which < .4) fresh.splice(pos,0,...fresh.splice(Math.floor(random()*fresh.length),1+Math.floor(random()*4)));
    else if (which < .6) fresh.splice(pos,0,fresh[pos] ?? '');
    else fresh.splice(pos,which < .8 ? 1 : 0,pick(repeated));
  }
  equal(old.join('\n')+(random()<.5?'\n':''), fresh.join('\n')+(random()<.5?'\n':''));
}
assert.ok(accelerated > 64000 && general > 0);
const odd = Buffer.from('[{"input":{"new":"\\u0041","old":"A"}}]');
assert.equal(nativeAnswers(odd), null);
const escapeCases = [
  {old:'a\\n\nb\n', new:'a\nb\n'},
  {old:'\n\n\n', new:'\n'},
  {old:'a\n""\r\né\n👋', new:'a\n"\t"\n👋\n'},
  {old:'\\n\n\n', new:'\n\\n\n'},
];
const mixed = Buffer.from(JSON.stringify(escapeCases.map(input => ({extra:{data:[true,null,'"']},input:{new:input.new, old:input.old}}))));
assert.deepEqual(JSON.parse(nativeAnswers(mixed).toString()), escapeCases.map(input=>diffPatch(input)));
console.log('Oracle comparisons passed:', checks, 'native:',accelerated,'fallback:',general,'extra JSON and escaping cases:',escapeCases.length+1);
