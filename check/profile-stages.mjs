import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { setFlagsFromString } from 'node:v8';

const marks = {};
let cpu = process.cpuUsage();
function record(name) {
  const used = process.cpuUsage(cpu);
  marks[name] = (used.user + used.system) / 1000;
  cpu = process.cpuUsage();
}
const { run } = await import(process.env.DIFF_IMPL || '../solve.js');
record('module');
if (process.env.DIFF_GC === 'synchronous') setFlagsFromString('--no-incremental-marking');
const text = readFileSync(join(process.env.MAKEFUN_INPUT_DIR, 'cases.json'), 'utf8');
record('read_and_decode');
const inputs = JSON.parse(text);
record('parse_json');
const results = [];
for (const entry of inputs) {
  results.push(run(entry.input));
  record('case_' + results.length);
}
const answer = JSON.stringify(results);
record('serialize');
writeFileSync(join(process.env.MAKEFUN_OUTPUT_DIR, 'answers.json'), answer);
record('write');
console.log(JSON.stringify(marks));
