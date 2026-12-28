"""Summarize the focal diagnostics. This is not a scale or acceptance gate."""
from pathlib import Path
import csv
import math
import statistics
import sys

e = Path(sys.argv[1])
with (e/'faults.csv').open() as f:
    rows = [r for r in csv.reader(f) if r[0] == 'prefix']
probes = {}
for line in (e/'social.log').read_text().splitlines():
    if line.startswith('privacy,'):
        _, sample, token, elapsed = line.split(',')
        category = 'missing' if token == '9999' else 'revoked'
        probes.setdefault(int(sample), {})[category] = int(elapsed)
if len(probes) != 40 or len({r[1] for r in rows}) != 11:
    raise RuntimeError('missing measurements')


def report(metric, values):
    numbers = sorted(values)
    count = len(numbers)
    p = lambda q: numbers[math.ceil(q*count)-1]
    print(metric, count, statistics.median(numbers), p(.95), p(.99), max(numbers), sep=',')


print('metric,n,median,p95,p99,max')
for i, metric in enumerate(('allocation_delta_bytes', 'single_step_us', 'recover_us', 'publish_us'), 4):
    report(metric, (int(r[i]) for r in rows))
for key in ('missing', 'revoked'):
    report('registry_512_' + key + '_ns', (r[key] for r in probes.values()))
report('registry_512_revoked_minus_missing_ns', (r['revoked']-r['missing'] for r in probes.values()))
