"""Recompute the evidence tables with nearest-rank percentiles. Python 3."""
import csv
import gzip
import json
from collections import defaultdict
from pathlib import Path
import sys


def require(ok, label):
    if not ok:
        raise ValueError(label)


def summarize(path):
    groups = defaultdict(list)
    peaks = defaultdict(int)
    with gzip.open(path / 'samples.csv.gz', 'rt') as raw:
        for record in csv.DictReader(raw):
            label = record.pop('run')
            phase = record.pop('phase')
            row = {k: int(v) for k, v in record.items()}
            peaks[label] = max(peaks[label], row['hwm_kib'])
            if row['sample'] >= 0:
                groups[label, phase].append(row)
    events = [json.loads(line) for line in (path / 'runs.jsonl').read_text().splitlines()]
    require(len(events) == len(peaks) == len({x['run'] for x in events}), 'coverage')
    digests = {}
    with (path / 'capacity.csv').open('w') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow('run profiles edges episodes A_props A_items A_property_bytes B_bytes '
                        'outcome actual_bytes activate_ns retained_usable_B peak_delta_KiB'.split())
        for event in events:
            label = event['run']
            backend, n, case = label.split('-')
            fields = list(map(int, event['events'][0].split()[1:]))
            h, edges, episodes, props, items, payload, wire = fields
            fit = wire <= 14 * 2**20 if backend == 'B' else max(items, props) <= 262144
            require(fit == ('rejected clean' not in event['events']), label)
            require(wire == 32 + 76*h + 28*edges + 30*episodes, label)
            outcome = 'retry_off' if not fit else 'limit' if case == 'limitA' else 'restore'
            if outcome == 'restore':
                digest = event['events'][-1].split()[-1]
                require(event['cross'] == digest, label)
                key = (n, 'base' if case in ('sweep', 'idle') else case)
                require(digests.setdefault(key, digest) == digest, label)
                if case != 'age':
                    expected = wire if backend == 'B' else 1587 + 11*int(n) + payload
                    require(event['bytes'] == expected, label)
            base = groups[label, 'baseline'][0]
            activation = groups[label, 'activate'][0]
            retained = activation['live_after'] - activation['live_before']
            writer.writerow([label, *fields, outcome, event.get('bytes', ''), activation['ns'],
                             retained, peaks[label] - base['hwm_kib']])
    with (path / 'summary.csv').open('w') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow('run phase n units_per_sample p50_ns p95_ns p99_ns max_ns cpu_p50_ns '
                        'units_per_s calls_p50 requested_p50_B peak_extra_usable_B'.split())
        for (label, phase), series in groups.items():
            n = len(series)
            require(n > 0 and len({r['units'] for r in series}) == 1, label)

            def q(key='ns', percent=50):
                return sorted(r[key] for r in series)[(percent*n - 1)//100]

            units = series[0]['units']
            # Last growth cohort may be partial. Do not assign a rate to it.
            rate = '' if not units or phase.startswith('grow') else round(
                units * n * 1e9 / max(1, sum(r['ns'] for r in series)), 2)
            writer.writerow([label, phase, n, units, q(), q(percent=95) if n >= 30 else '',
                             q(percent=99) if n >= 100 else '', q(percent=100), q('cpu_ns'),
                             rate, q('calls'), q('requested'),
                             max(r['peak_live'] - r['live_before'] for r in series)])


if __name__ == '__main__':
    summarize(Path(sys.argv[1]))
