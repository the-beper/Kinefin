# SPDX-FileCopyrightText: 2026 Kinefin contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Network-free tests of the vendored mpvqt and of the weekly check for a newer mpvqt release."""

from __future__ import annotations

import hashlib
import importlib.util
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("check_mpvqt_release", ROOT / "build/ci/check_mpvqt_release.py")
assert spec and spec.loader
release = importlib.util.module_from_spec(spec)
spec.loader.exec_module(release)


# The files Kinefin does not change, as the SHA-256 of their copies in https://download.kde.org/stable/mpvqt/mpvqt-1.2.1.tar.xz (SHA-256 6ff5f56a0edd8248073446e5cc038f47d4b17c46b6af43cf438123d0ac911189)
UNCHANGED = {
    "mpvabstractitem.cpp": "8700f1bb4021d161104c0b6fcee261ea66ba4ec1cef0c9cd302380080801e335",
    "mpvabstractitem.h": "44d93957d492327e61f664bab7e872b155763ecf8328a3abe00a7666d2113660",
    "mpvabstractitem_p.h": "b29775d3ff801e89df491f1f2a34f5c18457be34e00564730774a60072286ffe",
    "mpvcontroller.h": "d76a8768db7013bb557888f3c3ae42d5af0f97d01aa21ce9e2fa2cfe1d7f08ec",
    "mpvcontroller_p.h": "50a717619c02c52f463bd7a2e3d157b953ab1c77d5d6f6610553deea5b41237e",
}
CHANGED = ("mpvrenderer.cpp", "mpvrenderer.h", "mpvcontroller.cpp")


class VendoredMpvqtTest(unittest.TestCase):
    def test_the_unchanged_files_are_upstream_s(self) -> None:
        present = {path.name for path in (ROOT / "third_party/mpvqt").iterdir()}
        self.assertEqual(present, set(UNCHANGED) | set(CHANGED))
        for name, digest in UNCHANGED.items():
            with self.subTest(file=name):
                self.assertEqual(hashlib.sha256((ROOT / "third_party/mpvqt" / name).read_bytes()).hexdigest(), digest)

    def test_third_party_states_the_version_the_changed_sources_were_taken_from(self) -> None:
        version = release.vendored_version((ROOT / "THIRD_PARTY.md").read_text(encoding="utf-8"))
        for name in CHANGED:
            with self.subTest(file=name):
                source = (ROOT / "third_party/mpvqt" / name).read_text(encoding="utf-8")
                self.assertIn(f"Kinefin changes to mpvqt {version}:", source)

    def test_only_newer_stable_releases_count(self) -> None:
        self.assertEqual(release.newer_releases("1.2.1", ["1.2.1", "1.2.0", "1.10.0", "1.3.0", "2.0-rc1"]), ["1.3.0", "1.10.0"])
        self.assertEqual(release.newer_releases("1.2.1", ["1.2.1", "1.2.0", "1.1.1"]), [])
        self.assertEqual(release.newer_releases("1.2.1", [3, None, "١.٣.٠", "1." + "9" * 5000]), [])
        with self.assertRaises(ValueError):
            release.newer_releases("1.2.1", {"1.3.0": True})

    def test_a_missing_version_fails_closed(self) -> None:
        with self.assertRaises(ValueError):
            release.vendored_version("| `third_party/mpvqt/` | mpvqt | Yes | LGPL |")


if __name__ == "__main__":
    unittest.main()
