import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { diffPatch } from './kit/baselines/makefun-diff/vendor/makefun-diff/index.js';
import { run } from '../solve.js';

const source = readFileSync(new URL('../solve.js', import.meta.url), 'utf8');
const words = [''];
for (let length = 1; length <= 5; length++) {
  for (let bits = 0; bits < 2 ** length; bits++) {
    const text = Array.from({length}, (_,i) => ((bits >>> i) & 1) ? 'A' : 'B').join('\n');
    words.push(text, text+'\n');
  }
}
const samples = words.flatMap(old => words.map(fresh => ({old, new:fresh, expected:diffPatch({old, new:fresh})})));
let checks = 0, accepted = 0;
for (const mask of [0,1,3,7]) {
  const needle = 'const mask = capacity - 1;\n  const first = new Int32Array(capacity);';
  assert.equal(source.split(needle).length, 2);
  const variant = source.replace(needle, needle.replace('capacity - 1', String(mask)))+'\nexport {verifiedFast as attempt};\n';
  const {attempt} = await import('data:text/javascript;base64,'+Buffer.from(variant).toString('base64'));
  for (const pair of samples) {
    const answer = attempt(pair.old, pair.new);
    if (answer !== null) {
      assert.equal(answer, pair.expected);
      accepted++;
    }
    checks++;
  }
}
assert.ok(accepted > 0 && accepted < checks);
for (let k = 0; k < 48; k++) {
  const items = Array.from({length:90}, (_,i) => 'x'.repeat(85)+(i%6)+'q'.repeat(143)+i+'p'.repeat(79));
  const changed = items.slice();
  changed.splice(k%38,3,...changed.splice(53+(k%17),2));
  changed.splice(18+k%28,1,items[(k*7)%90]+'\ud800');
  if(k%3===0)changed.push('');
  const old=items.join('\n'), fresh=changed.join('\n');
  assert.equal(run({old,new:fresh}),diffPatch({old,new:fresh}));
}
console.log('Forced-collision comparisons',checks,'verified candidate paths',accepted,'large moved-block pairs',48);
