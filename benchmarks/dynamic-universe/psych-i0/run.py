"""One Linux process per measurement, one more per restored image."""
import csv
import gzip
import hashlib
import io
import json
import os
from pathlib import Path
import platform
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
BASE = 'd5afc00b08b017586fb808176ed8645231e941fe'


def matrix():
    for n in (1000, 10000):
        for case, e, m in [('off', 0, 0), ('base', 0, 0), ('medium', 4, 8),
                           ('rich', 12, 32), ('mixed', 0, 0)]:
            for backend in ('A', 'B'):
                yield backend, n, case, e, m
        yield 'B', n, 'age', 4, 8
    for backend in ('A', 'B'):
        yield backend, 1000, 'edges', 12, 0
        yield backend, 1000, 'memory', 0, 32
        yield backend, 10000, 'idle', 0, 0
        yield backend, 10000, 'memory', 0, 1
        yield backend, 30000, 'base', 0, 0
        yield backend, 30000, 'medium', 4, 8
    yield 'A', 10000, 'limitA', 0, 0
    yield 'scan', 10000, 'sweep', 0, 0


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run(*args):
    return subprocess.run(args, check=True, text=True, stdout=subprocess.PIPE).stdout.strip()


def main(exe, out):
    out.mkdir(parents=True, exist_ok=False)
    meta = dict(base=BASE, system=platform.platform(), cpu=run('lscpu').split('Model name:')[1].splitlines()[0].strip(),
                cpu_max=Path('/sys/fs/cgroup/cpu.max').read_text().strip(),
                memory_max=Path('/sys/fs/cgroup/memory.max').read_text().strip(),
                affinity=sorted(os.sched_getaffinity(0)), python=platform.python_version(),
                flags=(exe.parent / 'CMakeFiles/psych_i0.dir/flags.make').read_text().split('CXX_FLAGS = ')[1].strip(),
                compiler=run('c++', '--version').splitlines()[0], timestamp=run('date', '-u', '-Iseconds'),
                cmake=run('cmake', '--version').splitlines()[0], seed=3505,
                source_sha256={f.name: sha(f) for f in HERE.glob('*') if f.suffix in ('.hpp', '.cpp', '.txt', '.py')},
                binary_sha256=sha(exe), checks=run(exe).splitlines())
    (out / 'environment.json').write_text(json.dumps(meta, indent=2) + '\n')
    seen = {}
    with tempfile.TemporaryDirectory() as tmp, gzip.open(out / 'samples.csv.gz', 'wt') as stream, \
            (out / 'runs.jsonl').open('w') as log:
        writer = csv.writer(stream, lineterminator='\n')
        for index, (backend, n, case, e, m) in enumerate(matrix()):
            label = f'{backend}-{n}-{case}'
            print(label, flush=True)
            file = Path(tmp) / label
            args = [exe, backend, str(n), case, str(e), str(m), file]
            p = subprocess.run(args, text=True, capture_output=True)
            if p.returncode:
                raise RuntimeError(p.stderr)
            rows = csv.reader(io.StringIO(p.stdout))
            header = next(rows)
            if not index:
                writer.writerow(['run', *header])
            writer.writerows([label, *row] for row in rows)
            record = dict(run=label, events=p.stderr.splitlines())
            if file.exists():
                digest = p.stderr.split()[-1]
                other = subprocess.run([*args, 'verify'], text=True, capture_output=True, check=True)
                if other.stderr.split()[-2:] != ['cross', digest]:
                    raise RuntimeError(f'{label} cross-process mismatch')
                if case != 'age':
                    key = (n, 'base' if case in ('sweep', 'idle') else case)
                    if seen.setdefault(key, digest) != digest:
                        raise RuntimeError(f'{label} inequivalent final state')
                record.update(sha256=sha(file), bytes=file.stat().st_size, cross=digest)
                file.unlink()
            elif 'rejected clean' not in p.stderr and 'fullA' not in p.stderr:
                raise RuntimeError('missing archive')
            print(json.dumps(record), file=log, flush=True)


if __name__ == '__main__':
    main(Path(sys.argv[1]).resolve(), Path(sys.argv[2]))
