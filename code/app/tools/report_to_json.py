#!/usr/bin/env python3
"""Pretty-print a report JSON from stdin, or from a file argument."""

from __future__ import annotations

import json
import sys
from pathlib import Path


def main() -> None:
    raw = Path(sys.argv[1]).read_text() if len(sys.argv) == 2 else sys.stdin.read()
    print(json.dumps(json.loads(raw), indent=2))


if __name__ == "__main__":
    main()
