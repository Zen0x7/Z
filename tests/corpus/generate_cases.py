#!/usr/bin/env python3
"""Regenerate tests/corpus/cases.txt.

Run from the repository root after a change that alters what the compiler accepts:

    python3 tests/corpus/generate_cases.py

Every entry records what the compiler does today, so the manifest is a baseline: a later change that
flips an entry is a deliberate decision, not an accident. The corpus still asserts that nothing is
rejected without a diagnostic.
"""

import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
CORPUS = ROOT / "tests" / "corpus" / "cases.txt"
ZLANG = ROOT / "build" / "tools" / "zc" / "zlang"
DOCS = ROOT / "site" / "content" / "docs"
WORK = ROOT / "build" / "corpus-generate"


def first_code(text):
    match = re.search(r"error\[ZLANG(\d{4})\]", text)
    return match.group(1) if match else None


def run(arguments, cwd):
    result = subprocess.run(
        [str(ZLANG), *arguments, "--emit-c", "--c-output", str(WORK / "case.c")],
        cwd=cwd, capture_output=True, text=True)
    return result.returncode, first_code(result.stdout + result.stderr), result.stderr


def expectation(arguments, cwd):
    code, diagnostic, stderr = run(arguments, cwd)
    if code == 0:
        return "library" if "no main function" in stderr else "ok"
    if diagnostic is None:
        sys.exit(f"rejected without a diagnostic: {arguments} ({cwd})")
    return f"diag:{diagnostic}"


def docs_entries():
    entries = []
    for document in sorted(DOCS.rglob("*.md")):
        text = document.read_text()
        for index, match in enumerate(re.finditer(r"```zlang\n(.*?)```", text, re.S)):
            source = WORK / "block.zlang"
            source.write_text(match.group(1))
            kind = expectation([str(source)], WORK)
            entries.append((f"docs:{document.relative_to(ROOT).as_posix()}:{index}", kind))
    return entries


def main():
    if not ZLANG.exists():
        sys.exit(f"build the driver first: {ZLANG} is missing")
    WORK.mkdir(parents=True, exist_ok=True)
    entries = []

    # The bootstrap fixtures under `selfhost/tests/` are compiled by `zlang.cli.selfhost` against the
    # bootstrap project configuration, so their emitted C is not comparable to the browser toolchain.
    for pattern in ("examples/**/main.zlang",):
        for path in sorted(ROOT.glob(pattern)):
            entries.append((path.relative_to(ROOT).as_posix(),
                            expectation([str(path)], ROOT)))

    for path in sorted(ROOT.glob("tools/zc/tests/negative/*.zlang")):
        entries.append((path.relative_to(ROOT).as_posix(),
                        expectation([str(path)], ROOT)))

    for path in sorted(ROOT.glob("tools/zc/tests/*.zlang")):
        entries.append((path.relative_to(ROOT).as_posix(),
                        expectation([str(path)], ROOT)))

    for directory in sorted(ROOT.glob("tools/zc/tests/*_project")):
        if (directory / "main.zlang").exists():
            entries.append((f"project:{directory.relative_to(ROOT).as_posix()}",
                            expectation(["main.zlang"], directory)))

    entries.extend(docs_entries())
    entries.sort()

    lines = [
        "# Corpus manifest. One entry per line: <target>|<expectation>.",
        "# target: repository path, docs:<file>:<block-index> for a fenced zlang block, or",
        "# project:<dir>.",
        "# expectation: ok, library, diag:<code>.",
        "# Regenerate with tests/corpus/generate_cases.py after a deliberate behavior change.",
    ]
    for target, kind in entries:
        lines.append(f"{target}|{kind}")
    CORPUS.write_text("\n".join(lines) + "\n")

    counts = {}
    for _, kind in entries:
        key = kind.split(":")[0]
        counts[key] = counts.get(key, 0) + 1
    print(f"wrote {len(entries)} entries: {counts}")


if __name__ == "__main__":
    main()
