#!/usr/bin/env python3
import csv
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

def parse_int(value: str) -> int:
    return int(value.strip(), 0)

def check_partition_table(path: Path, flash_size: int) -> None:
    ranges = []
    with path.open(newline="", encoding="utf-8") as f:
        rows = csv.reader(line for line in f if line.strip() and not line.lstrip().startswith("#"))
        for row in rows:
            name, typ, subtype, offset, size, *rest = [x.strip() for x in row]
            start = parse_int(offset)
            length = parse_int(size)
            end = start + length
            assert end <= flash_size, f"{path.name}:{name} exceeds flash"
            for other_name, other_start, other_end in ranges:
                assert end <= other_start or start >= other_end, (
                    f"{path.name}:{name} overlaps {other_name}"
                )
            ranges.append((name, start, end))

def main() -> None:
    check_partition_table(ROOT / "partitions_4mb.csv", 4 * 1024 * 1024)
    check_partition_table(ROOT / "partitions_8mb.csv", 8 * 1024 * 1024)

    sample = {
        "id": 1,
        "type": "set_led",
        "r": 255,
        "g": 64,
        "b": 0,
        "brightness": 128,
    }
    encoded = json.dumps(sample, separators=(",", ":"))
    assert len(encoded) < 512
    assert len("esp32c6/sensor/availability") < 128
    print("project contract checks passed")

if __name__ == "__main__":
    main()
