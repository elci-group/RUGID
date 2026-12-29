"""Fail closed until all immutable directive rows have qualified evidence."""
import json
from pathlib import Path
import sys

ledger = json.loads((Path(__file__).resolve().parents[1]/"docs/rugid-ai-001-gates.json").read_text())
assert [x["id"] for x in ledger] == [f"P{i}" for i in range(11)], "missing, duplicate or reordered gate"
remaining = [row["id"] for row in ledger if row["state"] != "verified" or
             not all(row.get(k) for k in ("evidence", "profile"))]
if remaining:
    print("Release not qualified:", ", ".join(remaining), file=sys.stderr)
sys.exit(bool(remaining))
