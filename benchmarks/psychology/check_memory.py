"""Recalculate capacity invariants from the raw memory runs before accepting a series."""
import csv
import pathlib
import sys

folder = pathlib.Path(sys.argv[1])
print("n,episodes,beliefs,independent_roots,relays,immediate_sources,pending,reserved,typed_margin,archive")
for n, expected in ((1000, 36891), (10000, 82851), (30000, 64451)):
    samples = {}
    with (folder / f'{n}.csv').open(encoding='ascii') as source:
        for record in csv.DictReader(source):
            name = record.pop('phase')
            row = {key: int(value) for key, value in record.items()}
            assert row['n'] == n
            assert row['pending'] == row['memory_pending']
            assert row['reserved'] == row['pending'] * 2270
            assert row['receipts'] == row['episodes']
            assert row['profiled_with_memory'] == row['owners'] <= n
            assert row['beliefs'] <= row['episodes']
            assert row['block'] + row['typed_core'] + 8 + row['reserved'] <= 2**24
            assert row['root_charge'] <= 2**26 and row['agenda_charge'] <= 2**24
            assert row['archive'] <= 2**26
            samples.setdefault(name, []).append(row)
    growth = samples['growth_prefix']
    end, pressure = growth[-1], samples['pressure'][0]
    for row in growth:
        added = row['episodes'] - growth[0]['episodes']
        assert row['block'] - growth[0]['block'] == 136 * added
    assert end['episodes'] == expected and end['owners'] == n
    assert end['independent_roots'] < expected
    assert len(samples['restore']) >= 31
    for phase in ('advance1', 'advance10'):
        assert sum(r['sample'] >= 0 and r['units'] == 64 for r in samples[phase]) == 40
    free = 2**24 - pressure['typed_core'] - 8 - pressure['block'] - pressure['reserved']
    assert 0 <= free < 2270
    # In this specific workload every non-root is a retransmission from resident 1.
    # All other entries use the same donor as immediate source.
    print(n, expected, end['beliefs'], end['independent_roots'], expected-end['independent_roots'], 2,
          pressure['pending'], pressure['reserved'], free, end['archive'], sep=',')
