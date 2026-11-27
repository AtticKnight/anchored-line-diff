import hashlib
import json
import os
from pathlib import Path
from statistics import median
from subprocess import run
from time import perf_counter
from resource import getrusage, RUSAGE_CHILDREN

kit = Path('check/kit').resolve()
source = kit / 'practice/input'
expected = json.loads((kit / 'practice/reference/expected.json').read_text())['cases']
inputs = json.loads((source / 'cases.json').read_text())
assert [x['id'] for x in inputs] == [x['id'] for x in expected]
answers = [x['output'] for x in expected]

def clock():
    u = getrusage(RUSAGE_CHILDREN)
    return u.ru_utime + u.ru_stime

def benchmark(entry, label, count):
    times = []
    digest = None
    for i in range(count):
        directory = Path('check', label+str(i)).resolve()
        directory.mkdir(exist_ok=True)
        env = dict(os.environ, MAKEFUN_INPUT_DIR=str(source), MAKEFUN_OUTPUT_DIR=str(directory))
        cpu, wall = clock(), perf_counter()
        run(['node', str(entry)], env=env, check=True, timeout=90)
        elapsed = clock()-cpu
        raw = (directory / 'answers.json').read_bytes()
        assert json.loads(raw) == answers, label+' differs from official answers'
        hashed = hashlib.sha256(raw).hexdigest()
        if digest is not None:
            assert digest == hashed
        digest = hashed
        times.append(elapsed)
        print(label, i+1, 'cpu_ms', round(elapsed*1000), 'wall_ms', round((perf_counter()-wall)*1000), flush=True)
    return median(times)

# Alternate the order in each pair so frequency scaling and cache state do
# not consistently favor one implementation. Each run has a fresh process.
entry_times, old_times = [], []
for pair in range(9):
    candidates = [('entry', Path('main.ts'), entry_times), ('previous', Path('check/previous/main.ts'), old_times)]
    if pair % 2: candidates.reverse()
    for name, file, bucket in candidates:
        bucket.append(benchmark(file, name + '-pair-' + str(pair), 1))
print('Paired medians, ms:', round(median(entry_times)*1000,2), round(median(old_times)*1000,2))
print('Paired speedup:', round(median(b/a for a,b in zip(entry_times,old_times)),4))
house = benchmark(kit / 'baselines/makefun-diff/main.ts', 'house', 2)
print('Official answers identical:', len(answers), 'of', len(inputs), 'speedup against house:', round(house/median(entry_times),2))
