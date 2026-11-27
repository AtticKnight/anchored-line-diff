import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { run } from './solve.js';

const input = process.env.MAKEFUN_INPUT_DIR ?? '/input';
const output = process.env.MAKEFUN_OUTPUT_DIR ?? '/output';
const cases = JSON.parse(readFileSync(join(input,'cases.json'),'utf8'));
const answers = cases.map(({ input }) => run(input));
writeFileSync(join(output,'answers.json'), JSON.stringify(answers));
