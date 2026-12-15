"""Check I4 receipt vectors and the independent running balance."""
from collections import defaultdict
from pathlib import Path
import sys


def audit(path):
    balances = {50: 500, 51: 500, 52: 0, 53: 0}
    vectors = defaultdict(dict)
    outcomes = {}
    consumed = set()
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        if not line.startswith("I4 material "):
            continue
        checkpoint, recipe, version, outcome, stock, quantity, reservation = (
            int(word) for word in line.split()[2:]
        )
        assert recipe == 2 and version == 1 and 0 <= outcome <= 3
        assert stock in balances and stock not in vectors[checkpoint] and quantity > 0
        if reservation:
            assert reservation < checkpoint and reservation not in consumed
            consumed.add(reservation)
        delta = -quantity if reservation else quantity
        vectors[checkpoint][stock] = delta
        balances[stock] += delta
        assert balances[stock] >= 0
        assert outcomes.setdefault(checkpoint, outcome) == outcome

    ordinary = {50: -4, 51: -3, 52: 2, 53: 1}
    failed = {50: -4, 51: -3, 53: 1}
    expected = [
        (1, ordinary), (2, failed), *((0, ordinary) for _ in range(4)),
        (0, {50: -4, 52: 2}), (0, {51: -3, 53: 1}),
    ]
    assert [(outcomes[key], vectors[key]) for key in vectors] == expected
    assert len(consumed) == 14 and balances == {50: 472, 51: 479, 52: 12, 53: 7}
    print(path, "checkpoints", len(vectors), "reservations consumed", len(consumed), "balances", balances)


if __name__ == "__main__":
    assert len(sys.argv) > 1
    for log in sys.argv[1:]:
        audit(log)
