#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Kinefin contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Starts the real kinefin binary offscreen and fails on any QML load problem.

Usage: shell_smoke.py <kinefin binary>. The app must still be running after the grace period (killed by this script, which is the pass), with a private HOME-like tree and its own session bus; any QML warning, a crash or an early exit fails.
"""
import glob
import os
import subprocess
import sys
import tempfile

GRACE_SECONDS = 6
BAD_MARKERS = ("qml:", ".qml:", "is not a type", "failed to load", "Cannot assign", "ReferenceError", "TypeError", "Unable to", "Could not load")


# Kirigami's PageRow creates every pushed page without a parent and places it right after; Qt 6.11.2 with Kirigami 6.31 warns about that for any pageStack.push, even of an empty Kirigami.Page (observed: initialPage is silent, every push warns). Inferred harmless; everything else still fails the test.
KNOWN_NOISE = ("Created graphical object was not placed in the graphics scene",)

# The animation driver of a window closed while a page slide is settling is stopped once too often (Qt 6.11.2, offscreen): teardown noise of the framework, not of the shell
KNOWN_NOISE += ("QUnifiedTimer::stopAnimationDriver: driver is not running",)

# The thumbnails of the online images page are provider URLs that a test cannot answer: the image reports the failure whatever it is, after its QML type's name (QQuickImage, FadeInImage)
KNOWN_NOISE += ("Error transferring https://",)

# The offscreen platform has no window stacking: the return from picture in picture raises the main window
KNOWN_NOISE += ("This plugin does not support raise()",)

# The offscreen platform cannot hand size hints on: the picture-in-picture window's minimum height follows the video's shape
KNOWN_NOISE += ("This plugin does not support propagateSizeHints()",)

# Kirigami 6.33's PageRow reads the gradient of a page's background in a binding while pages move (hasOpaqueBackground), and QQuickRectangle::gradient has no change signal (Qt 6.11.2 and 6.12.1), so Qt warns at every push and pop; the pages cannot avoid it
KNOWN_NOISE += ("kirigami/controls/PageRow.qml:1061:25 depends on non-bindable properties",)

# The desktop style's context menu of a text field binds Paste (standard key 10: Ctrl+V and Shift+Insert) with a single sequence, so Qt warns each time the menu opens (qqc2-desktop-style 6.33, MenuItem.qml:85); the app cannot change the style's menu
KNOWN_NOISE += ("Only binding to one of multiple key bindings associated with 10.",)


# KINEFIN_START_PAGE opens Settings as a page, About as a popup, or the sign-in and Home pages without a session;
# None is the plain Servers page.
PAGES = (None, "settings", "about", "login", "home")


def stored_layout(home: str) -> str | None:
    """The main.layout that the run left in its profile's settings file, None when none is stored."""
    for path in glob.glob(f"{home}/data/kinefin/profiles/*/kinefin.conf"):
        section = ""
        with open(path, encoding="utf-8") as settings:
            for line in settings:
                line = line.strip()
                if line.startswith("["):
                    section = line
                elif section == "[main]" and line.startswith("layout="):
                    return line.partition("=")[2]
    return None


def run(binary: str, page: str | None, arguments: tuple[str, ...] = (), layout: str | None = None) -> int:
    label = " ".join([page or "servers", *arguments])
    with tempfile.TemporaryDirectory() as home:
        env = dict(os.environ)
        env.update(
            QT_QPA_PLATFORM="offscreen",
            # Without these the app's messages never reach stderr under a bare session bus.
            QT_LOGGING_TO_CONSOLE="1",
            QT_FORCE_STDERR_LOGGING="1",
            XDG_DATA_HOME=f"{home}/data",
            XDG_CONFIG_HOME=f"{home}/config",
            XDG_CACHE_HOME=f"{home}/cache",
            XDG_RUNTIME_DIR=f"{home}/run",
        )
        if page:
            env["KINEFIN_START_PAGE"] = page
        os.makedirs(env["XDG_RUNTIME_DIR"], mode=0o700)
        command = ["dbus-run-session", "--", "timeout", "--signal=TERM", str(GRACE_SECONDS), binary, *arguments]
        result = subprocess.run(command, env=env, capture_output=True, text=True)
        output = result.stdout + result.stderr
        # timeout(1) answers 124 when it had to stop a still-running app: the pass.
        if result.returncode != 124:
            print(f"kinefin ({label}) exited early with {result.returncode}:\n{output}")
            return 1
        bad = [
            line
            for line in output.splitlines()
            if any(marker in line for marker in BAD_MARKERS) and not any(noise in line for noise in KNOWN_NOISE)
        ]
        if bad:
            print(f"QML problems ({label}):\n" + "\n".join(bad))
            return 1
        # A layout flag also becomes the Interface Layout setting of the profile
        if layout and stored_layout(home) != layout:
            print(f"kinefin ({label}) did not store layout={layout}: {stored_layout(home)!r}")
            return 1
    return 0


def main() -> int:
    binary = os.path.abspath(sys.argv[1])
    if (
        any(run(binary, page) for page in PAGES)
        or run(binary, None, ("--tv",), "tv")
        # The start after Restart Now: the hidden option is accepted, and the Settings page it opens once the cover goes loads without a warning (the output cannot tell whether the page showed)
        or run(binary, None, ("--profile=default", "--open-settings"))
    ):
        return 1
    print("shell loaded without QML problems")
    return 0


if __name__ == "__main__":
    sys.exit(main())
