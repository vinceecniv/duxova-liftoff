#!/usr/bin/env python3
"""Count how much of Dux Shell is translated, for i18n/shell.json. Usage: i18n/shell.py <translations/poexports of Dux Shell>"""
import json
import sys
from pathlib import Path


def texts(value):
    if isinstance(value, dict): return [t for v in value.values() for t in texts(v)]
    return [value]


found = {}
for file in sorted(Path(sys.argv[1]).glob("*.json")):
    all_ = texts(json.loads(file.read_text()))
    if all_: found[file.stem] = int(100 * sum(map(bool, all_)) / len(all_))
Path(__file__).with_name("shell.json").write_text(json.dumps(found, indent=1) + "\n"); print(found)
