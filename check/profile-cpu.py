import json, os, subprocess, statistics
from pathlib import Path
from resource import RUSAGE_CHILDREN, getrusage

def clock():
    used = getrusage(RUSAGE_CHILDREN)
    return 1000 * (used.ru_utime + used.ru_stime)

# The external timer includes Node's startup. Stage samples use process CPU
# inside that same invocation, including the first call of the actual solver.
expected = json.loads(Path('check/kit/practice/reference/expected.json').read_text())['cases']
reference = [case['output'] for case in expected]
source = str(Path('check/kit/practice/input').resolve())
modes = [
    ('native-empty', ['node', '-e', ''], '', ''),
    ('empty-typescript', ['node', 'check/empty.ts'], '', ''),
    ('candidates-normal-gc', ['node', 'check/profile-stages.mjs'], '../solve.js', ''),
    ('candidates-synchronous-gc', ['node', 'check/profile-stages.mjs'], '../solve.js', 'synchronous'),
    ('scored-normal-gc', ['node', 'check/profile-stages.mjs'], './previous/solve.js', ''),
    ('scored-synchronous-gc', ['node', 'check/profile-stages.mjs'], './previous/solve.js', 'synchronous'),
    ('original-main', ['node', 'check/previous/main.ts'], '', '')
]
buckets = {name: [] for name, *_ in modes}
stages = {name: {} for name, *_ in modes}
directory = Path('check/profile-output')
directory.mkdir(exist_ok=True)
for turn in range(5):
    ordered = modes[turn:] + modes[:turn]
    for name, args, module, gc in ordered:
        env = dict(os.environ, DIFF_IMPL=module, DIFF_GC=gc, MAKEFUN_INPUT_DIR=source,
                   MAKEFUN_OUTPUT_DIR=str(directory.resolve()))
        before = clock()
        result = subprocess.run(args,env=env,check=True,capture_output=True,text=True,timeout=60)
        buckets[name].append(round(clock()-before,2))
        if not name.startswith(('native-empty','empty-type')):
            assert json.loads((directory/'answers.json').read_text()) == reference
        if result.stdout.strip():
            values = json.loads(result.stdout.strip())
            for key,value in values.items():
                stages[name].setdefault(key,[]).append(value)
for name, *_ in modes:
    print('PROFILE',name,'total',buckets[name],'medians',
          {stage:round(statistics.median(t),2) for stage,t in stages[name].items()})
