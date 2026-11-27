import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { nativeAnswers } from './native.js';

const source = process.env.MAKEFUN_INPUT_DIR ?? '/input';
const target = process.env.MAKEFUN_OUTPUT_DIR ?? '/output';
const raw = readFileSync(join(source, 'cases.json'));
let answers = nativeAnswers(raw);
if (answers === null) {
  const { run } = await import('./solve.js');
  const cases = JSON.parse(raw.toString('utf8'));
  answers = Buffer.from(JSON.stringify(cases.map(({ input }) => run(input))));
}
writeFileSync(join(target, 'answers.json'), answers);
