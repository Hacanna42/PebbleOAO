#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Prepare or validate Marie release names and handwritten release notes."""

from __future__ import annotations

import argparse
import re
import subprocess
from collections.abc import Iterable
from dataclasses import dataclass
from pathlib import Path
from typing import Literal, assert_never

RELEASES = Path(__file__).resolve().parents[1] / "docs" / "releases"
TAG = re.compile(r"(v\d+\.\d+\.\d+)-ver(\d{3,})-([a-z]+(?:-[a-z]+)*)")


@dataclass(frozen=True)
class PrepareCmd:
    kind: Literal["prepare"]
    base: str
    dessert: str
    notes: Path


@dataclass(frozen=True)
class CheckCmd:
    kind: Literal["check"]
    tag: str


Command = PrepareCmd | CheckCmd


def history(
    directory: Path, extra_tags: Iterable[str] = ()
) -> list[tuple[int, str, str]]:
    tags = {path.stem for path in directory.glob("*.md")} | set(extra_tags)
    records = sorted(
        (int(m[2]), m[3], tag) for tag in tags if (m := TAG.fullmatch(tag)) is not None
    )
    used: list[str] = []
    for expected, (number, dessert, tag) in enumerate(records, 1):
        if number != expected:
            raise ValueError(f"Release sequence is invalid: {tag}")
        if used and dessert == used[-1]:
            continue
        if dessert in used:
            raise ValueError(f"Dessert already used: {dessert}")
        if dessert[0] != chr(97 + len(used) % 26):
            raise ValueError(f"Dessert initial is invalid: {tag}")
        used.append(dessert)
    return records


def next_tag(
    directory: Path, base: str, dessert: str, extra_tags: Iterable[str] = ()
) -> str:
    if not re.fullmatch(r"v\d+\.\d+\.\d+", base):
        raise ValueError("Base must be the PebbleOS version, for example v4.37.0")
    slug = dessert.strip().lower().replace(" ", "-")
    if not re.fullmatch(r"[a-z]+(?:-[a-z]+)*", slug):
        raise ValueError("Use an English dessert name, separated by spaces or hyphens")
    extra = list(extra_tags)
    tag = f"{base}-ver{len(history(directory, extra)) + 1:03d}-{slug}"
    history(directory, [*extra, tag])
    if len(tag) > 31:
        raise ValueError(
            "Choose a shorter dessert so the complete firmware version fits 31 chars"
        )
    return tag


def title(tag: str) -> str:
    match = TAG.fullmatch(tag)
    if match is None:
        raise ValueError(f"Invalid Marie release tag: {tag}")
    return f"{match[1]}-ver{match[2]}-{match[3].replace('-', ' ')}"


def remote_tags() -> list[str]:
    def run(*args: str) -> str:
        return subprocess.check_output(args, text=True).strip()

    repo = run("gh", "repo", "view", "--json", "nameWithOwner", "--jq", ".nameWithOwner")
    releases = run(
        "gh", "api", f"repos/{repo}/releases", "--paginate", "--jq", ".[].tag_name"
    )
    tags = run("gh", "api", f"repos/{repo}/tags", "--paginate", "--jq", ".[].name")
    return releases.splitlines() + tags.splitlines()


def parse_command(argv: list[str] | None = None) -> tuple[argparse.ArgumentParser, Command]:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    prep = sub.add_parser("prepare")
    prep.add_argument("--base", required=True)
    prep.add_argument("--dessert", required=True)
    prep.add_argument("--notes", type=Path, required=True)
    chk = sub.add_parser("check")
    chk.add_argument("tag")
    args = parser.parse_args(argv)
    if args.command == "prepare":
        return parser, PrepareCmd("prepare", args.base, args.dessert, args.notes)
    return parser, CheckCmd("check", args.tag)


def execute(cmd: Command) -> str:
    match cmd:
        case PrepareCmd(base=base, dessert=dessert, notes=notes):
            tag = next_tag(RELEASES, base, dessert, remote_tags())
            body = notes.read_text().strip()
            if not body:
                raise ValueError(
                    "Write the release's actual changes before preparing it"
                )
            RELEASES.mkdir(parents=True, exist_ok=True)
            with (RELEASES / f"{tag}.md").open("x") as output:
                output.write(body + "\n")
            return tag
        case CheckCmd(tag=tag):
            if tag not in {r[2] for r in history(RELEASES)} or len(tag) > 31:
                raise ValueError("Tag must match a prepared release in docs/releases")
            if not (RELEASES / f"{tag}.md").read_text().strip():
                raise ValueError("Release notes cannot be empty")
            return title(tag)
        case _:
            assert_never(cmd)


def main() -> None:
    parser, cmd = parse_command()
    try:
        print(execute(cmd))
    except ValueError as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
