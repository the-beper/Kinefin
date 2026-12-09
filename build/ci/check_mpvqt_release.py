#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Kinefin contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Fail when mpvqt has a stable release newer than the copy vendored in third_party/mpvqt (the version THIRD_PARTY.md states)."""

from __future__ import annotations

import json
from pathlib import Path
import re
import sys
import urllib.request


ROOT = Path(__file__).resolve().parents[2]
# mpvqt's project on release-monitoring.org, the database the update checker of the Flatpak manifest reads for the other sources
RELEASES = "https://release-monitoring.org/api/v2/versions/?project_id=370634"
VENDORED = re.compile(r"^\| `third_party/mpvqt/` \| \[mpvqt\]\([^)]+\) ([0-9]+(?:\.[0-9]+)+),", re.MULTILINE)
VERSION = re.compile(r"[0-9]{1,6}(?:\.[0-9]{1,6})+\Z")
# A version list is a few kilobytes: a longer answer is not the API's
MAX_BODY = 1_000_000


def vendored_version(third_party: str) -> str:
    """The mpvqt version in the vendored table of THIRD_PARTY.md."""
    found = VENDORED.search(third_party)
    if found is None:
        raise ValueError("THIRD_PARTY.md states no version of the vendored mpvqt")
    return found.group(1)


def key(version: str) -> tuple[int, ...]:
    return tuple(int(part) for part in version.split("."))


def newer_releases(vendored: str, stable: object) -> list[str]:
    """The stable releases above the vendored one, oldest first."""
    if not isinstance(stable, list):
        raise ValueError("the release list is not a list")
    return sorted((v for v in stable if isinstance(v, str) and VERSION.match(v) and key(v) > key(vendored)), key=key)


def main() -> int:
    try:
        vendored = vendored_version((ROOT / "THIRD_PARTY.md").read_text(encoding="utf-8"))
        with urllib.request.urlopen(RELEASES, timeout=30) as response:
            body = response.read(MAX_BODY + 1)
        if len(body) > MAX_BODY:
            raise ValueError("the answer is too long")
        newer = newer_releases(vendored, json.loads(body)["stable_versions"])
    except (OSError, ValueError, KeyError, TypeError, RecursionError) as error:
        print(f"check_mpvqt_release: {error}", file=sys.stderr)
        return 1
    if newer:
        print(f"mpvqt {', '.join(newer)} is out, third_party/mpvqt has {vendored}: CONTRIBUTING.md (Building) says how to update it", file=sys.stderr)
        return 1
    print(f"third_party/mpvqt has {vendored}, the latest stable mpvqt")
    return 0


if __name__ == "__main__":
    sys.exit(main())
