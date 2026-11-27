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

ours = benchmark(Path('main.ts'), 'entry', 4)
previous = benchmark(Path('check/previous/main.ts'), 'previous', 4)
print('Median speedup over previous JavaScript entry:', round(previous/ours,2), flush=True)
house = benchmark(kit / 'baselines/makefun-diff/main.ts', 'house', 2)
print('Official answers identical:', len(answers), 'of', len(inputs), 'median CPU speedup:', round(house/ours,2))
