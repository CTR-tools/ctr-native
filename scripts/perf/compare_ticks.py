"""Compare --tick-trace outputs in order, without resynchronizing on a mismatch."""

import argparse
from itertools import zip_longest
from pathlib import Path


def compare(reference, candidate):
    count = 0
    for count, (left, right) in enumerate(zip_longest(reference, candidate), 1):
        if left is None or right is None:
            missing = "reference" if left is None else "candidate"
            raise ValueError(f"Tick {count}: {missing} ended early")
        if not left.endswith("\n") or not right.endswith("\n"):
            raise ValueError(f"Tick {count}: incomplete record")
        if left == right:
            continue
        context = "frame"
        for a, b in zip_longest(left.split(), right.split(), fillvalue="<end>"):
            if a != b:
                raise ValueError(f"Tick {count}, {context}: expected {a}, got {b}")
            if a.startswith("characterID="):
                context = "adventure"
            elif a.startswith(("pad=", "bucket=", "objectBucket=")):
                context = a
            elif a.startswith(("driverID=", "objectIndex=")):
                context += " " + a
    if not count:
        raise ValueError("Empty trace")
    return count


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("candidate", type=Path)
    args = parser.parse_args()
    try:
        with args.reference.open(encoding="ascii") as a, args.candidate.open(encoding="ascii") as b:
            print(f"{compare(a, b)} matching ticks")
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")
