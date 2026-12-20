"""Verify cumulative I5 balances and receipt identity independently of CoreRPG."""

import sys
from pathlib import Path


def audit(path):
    observed = {"active": {}, "closed": {}}
    ids = set()
    for row in Path(path).read_text(encoding="utf-8").splitlines():
        parts = row.split()
        if parts[:1] != ["I5"]:
            continue
        phase = parts[1]
        group, first, second, third, *balances = map(int, parts[2:])
        assert first < second < third, (group, phase, first, second, third)
        assert not {first, second, third} & ids, "a receipt was reused"
        ids.update((first, second, third))
        assert group not in observed[phase], (group, phase)
        observed[phase][group] = balances

    samples = int(Path(path).stem) // 100
    assert set(observed["active"]) == set(observed["closed"]) == set(range(samples))
    for group in range(samples):
        initial, source, transit, received, demand = observed["active"][group]
        assert initial == 10 and (source, transit, received, demand) == (4, 6, 0, 8)
        assert source + transit + received == initial
        end_source, end_transit, end_received, losses, pending = observed["closed"][group]
        assert (end_source, end_transit, end_received, losses, pending) == (4, 0, 5, 1, 3)
        assert end_source + end_transit + end_received + losses == initial
        assert demand - end_received == pending
    print(f"{path}: {samples} active and completed groups, {len(ids)} unique causal IDs, balances PASS")


if __name__ == "__main__":
    for argument in sys.argv[1:]:
        audit(argument)
