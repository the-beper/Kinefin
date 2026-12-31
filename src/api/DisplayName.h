// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

namespace Kinefin {

// A character that a name from the server may not hold, because it reorders or hides text: the embedding, override and isolate controls, the tag characters, every other format character except the five that scripts and emoji sequences need (soft hyphen, ZWNJ, ZWJ, LRM, RLM), and the four Hangul fillers, which draw nothing
bool isRefusedNameCharacter(char32_t c);

// A name from the server as it is shown on one line, the one rule for every user name: control characters, line separators and the two characters that draw a blank without being white space for Unicode (U+2800 BRAILLE PATTERN BLANK, U+1D159 MUSICAL SYMBOL NULL NOTEHEAD) become spaces, each refused character becomes U+FFFD (so it stays visible at either end and is never trimmed away), the white space is simplified and the invisible characters scripts need are dropped at the end, where they show nothing; empty when no visible character is left, that is when the name holds only white space and characters that draw nothing (the default-ignorable ones it does not replace), wherever they are
QString displayName(const QString &name);

// For each name, "" or the short tail that tells it from the other names of the list that look the same: the last four characters of its key, twice as many each time those still collide, up to the whole key. Two names look the same when their shown forms match once every character that draws nothing (soft hyphen, joiners, direction marks, combining grapheme joiner, variation selectors and the other default-ignorable ones) is removed anywhere, then NFKC, and then either case folding or the confusable skeleton of UTS #39 (from ICU) followed by case folding, so that letters that only look the same (a Latin and a Cyrillic "a") count as the same; a name linked to two others by the two rules puts all three in one group. After the labels are built, one that still looks the same as the label of another user by the same rules (a user really named "Anna (3f2a)") gets a tail too, or a longer one, until no two users have labels that look alike. `keys` holds one string per name that is unique to its user (the user id, compared in lower case); without it the key is the SHA-256 of the raw name, and a key that is not hexadecimal like the Jellyfin ids gives way to its own SHA-256, so that no two tails look alike. Entries with one key are one user and need no tail; a name that shows nothing never gets one. Pure, and public only so that a test can call it: the lists that show names side by side use distinctDisplayNames()
QStringList nameDistinguishers(const QStringList &names, const QStringList &keys = {});

// Each name as displayName() shows it, followed by its distinguisher in parentheses where nameDistinguishers() gives one: "Anna (3f2a)". The names and the keys are the raw ones, the result is for a plain-text label
QStringList distinctDisplayNames(const QStringList &names, const QStringList &keys = {});

} // namespace Kinefin
