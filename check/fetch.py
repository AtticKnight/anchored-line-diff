from pathlib import Path, PurePosixPath
from shutil import copyfileobj
from tarfile import open as open_tar
from urllib.request import Request, urlopen

base = Path('check/kit')
base.mkdir(exist_ok=True)
url = 'https://make.fun/c/diff-speed-01-run-20261126/kit'
request = Request(url, headers={'User-Agent': 'AtticKnight exact diff benchmark'})
with urlopen(request, timeout=60) as response, open_tar(fileobj=response, mode='r|gz') as kit:
    for entry in kit:
        parts = PurePosixPath(entry.name).parts
        if not entry.isfile() or len(parts) < 2 or '..' in parts or parts[0].startswith('/'):
            continue
        name = '/'.join(parts[1:])
        if not name.startswith(('practice/', 'baselines/makefun-diff/')):
            continue
        path = base / name
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open('wb') as destination:
            copyfileobj(kit.extractfile(entry), destination)
