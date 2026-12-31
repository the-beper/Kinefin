// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "api/DisplayName.h"

#include <KLocalizedString>

#include <QCryptographicHash>
#include <QHash>
#include <QList>
#include <QSet>

#include <unicode/unistr.h>
#include <unicode/uspoof.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <numeric>
#include <string>
#include <utility>

namespace Kinefin {
namespace {
constexpr char32_t kReplacement = 0xfffd;
// The first length of a tail; one that still collides doubles, up to the whole key
constexpr qsizetype kDistinguisherChars = 4;

bool isAllowedInvisible(char32_t c)
{
    return c == 0xad || (c >= 0x200c && c <= 0x200f);
}

bool isHangulFiller(char32_t c)
{
    return c == 0x115f || c == 0x1160 || c == 0x3164 || c == 0xffa0;
}

bool isControl(char32_t c)
{
    return c < 0x20 || (c >= 0x7f && c <= 0x9f) || c == 0x2028 || c == 0x2029;
}

// What draws a blank like a space without being white space or default-ignorable for Unicode: the blank Braille pattern and the null notehead of music
bool isBlank(char32_t c)
{
    return c == 0x2800 || c == 0x1d159;
}

// The Default_Ignorable_Code_Point set of Unicode: what draws nothing, so a name that holds some looks like the same name without them; displayName() lets through the soft hyphen, the joiners and direction marks, the combining grapheme joiner, the Khmer inherent vowels, the Mongolian and variation selectors and some unassigned points, and replaces the other ones; a name of only the ones it lets through and white space is empty
bool isInvisible(char32_t c)
{
    const auto in = [c](char32_t first, char32_t last) { return c >= first && c <= last; };
    return c == 0xad || c == 0x34f || c == 0x61c || in(0x115f, 0x1160) || in(0x17b4, 0x17b5)
           || in(0x180b, 0x180f) || in(0x200b, 0x200f) || in(0x202a, 0x202e) || in(0x2060, 0x206f)
           || c == 0x3164 || in(0xfe00, 0xfe0f) || c == 0xfeff || c == 0xffa0 || in(0xfff0, 0xfff8)
           || in(0x1bca0, 0x1bca3) || in(0x1d173, 0x1d17a) || in(0xe0000, 0xe0fff);
}

// ICU's checker of Unicode's confusables, opened once; null when ICU cannot load its data, and then letters that only look alike are not compared
const USpoofChecker *spoofChecker()
{
    // The skeleton calls take a const checker and are thread-safe
    static const icu::LocalUSpoofCheckerPointer checker([] {
        UErrorCode status = U_ZERO_ERROR;
        USpoofChecker *opened = uspoof_open(&status);
        return U_SUCCESS(status) ? opened : nullptr;
    }());
    return checker.getAlias();
}

// The confusable skeleton of UTS #39: letters that look alike (a Latin and a Cyrillic "a", "0" and "O", "I" and "l", "m" and "rn") get the same one; the text itself when ICU fails
QString skeleton(const QString &text)
{
    const USpoofChecker *checker = spoofChecker();
    if (!checker || text.size() > std::numeric_limits<int32_t>::max())
        return text;
    const icu::UnicodeString source(false, reinterpret_cast<const UChar *>(text.utf16()),
                                    static_cast<int32_t>(text.size()));
    icu::UnicodeString result;
    UErrorCode status = U_ZERO_ERROR;
    uspoof_getSkeletonUnicodeString(checker, 0, source, result, &status);
    if (U_FAILURE(status))
        return text;
    return QString(reinterpret_cast<const QChar *>(result.getBuffer()), result.length());
}

// Two shown names look the same when either form matches: without the characters that draw nothing, after NFKC and case folding, or the same through the confusable skeleton before the case folding. One form cannot hold both relations: "I" is the capital of "i" but looks like "l"
std::pair<QString, QString> comparisonKeys(const QString &shown)
{
    std::u32string visible;
    for (const char32_t c : shown.toStdU32String()) {
        if (!isInvisible(c))
            visible.push_back(c);
    }
    const QString normalized =
        QString::fromStdU32String(visible).simplified().normalized(QString::NormalizationForm_KC);
    return {normalized.toCaseFolded(), skeleton(normalized).toCaseFolded()};
}

// The indexes of the texts that look the same, one list per group, linked through either form of comparisonKeys() (so "BILL", "Bill" and "BiII" are one group); an empty text is in no group
QList<QList<qsizetype>> lookAlikeGroups(const QStringList &texts)
{
    const qsizetype count = texts.size();
    QList<qsizetype> parent(count);
    std::iota(parent.begin(), parent.end(), qsizetype(0));
    const auto root = [&parent](qsizetype i) {
        while (parent.at(i) != i) {
            parent[i] = parent.at(parent.at(i));
            i = parent.at(i);
        }
        return i;
    };
    const auto link = [&](QHash<QString, qsizetype> &firstWith, const QString &key, qsizetype i) {
        const auto first = firstWith.constFind(key);
        if (first == firstWith.cend())
            firstWith.insert(key, i);
        else
            parent[root(i)] = root(first.value());
    };
    QHash<QString, qsizetype> firstWithCase;
    QHash<QString, qsizetype> firstWithLook;
    for (qsizetype i = 0; i < count; ++i) {
        if (texts.at(i).isEmpty())
            continue;
        const auto [byCase, byLook] = comparisonKeys(texts.at(i));
        link(firstWithCase, byCase, i);
        link(firstWithLook, byLook, i);
    }
    QHash<qsizetype, QList<qsizetype>> groups;
    for (qsizetype i = 0; i < count; ++i) {
        if (!texts.at(i).isEmpty())
            groups[root(i)].append(i);
    }
    return groups.values();
}

QString label(const QString &shown, const QString &tail)
{
    if (tail.isEmpty())
        return shown;
    return i18nc("@item a user name followed by characters that tell the user from another one "
                 "with the same name: %1 is the name, %2 the characters",
                 "%1 (%2)", shown, tail);
}
} // namespace

bool isRefusedNameCharacter(char32_t c)
{
    if (isAllowedInvisible(c))
        return false;
    return isHangulFiller(c) || QChar::category(c) == QChar::Other_Format;
}

QString displayName(const QString &name)
{
    std::u32string points = name.toStdU32String();
    for (char32_t &c : points) {
        if (isRefusedNameCharacter(c))
            c = kReplacement;
        else if (isControl(c) || isBlank(c))
            c = U' ';
    }
    std::u32string shown = QString::fromStdU32String(points).simplified().toStdU32String();
    // What the name ends with shows nothing: the white space and the invisible characters scripts need go
    while (!shown.empty() && (QChar::isSpace(shown.back()) || isAllowedInvisible(shown.back())))
        shown.pop_back();
    // No visible character left, only white space and characters that draw nothing wherever they are (a variation selector alone), means an empty result
    if (std::all_of(shown.cbegin(), shown.cend(),
                    [](char32_t c) { return QChar::isSpace(c) || isInvisible(c); }))
        return {};
    return QString::fromStdU32String(shown);
}

QStringList nameDistinguishers(const QStringList &names, const QStringList &keys)
{
    const qsizetype count = names.size();
    QStringList shown;
    QStringList ids;
    for (qsizetype i = 0; i < count; ++i) {
        shown.append(displayName(names.at(i)));
        const QString key = i < keys.size() ? keys.at(i).toLower() : QString();
        // The tail is shown: a key that is not plain hexadecimal like the Jellyfin ids (an id from a hostile server, or one whose letters look alike, such as "1" and "l") gives way to its hash, and a missing one to the hash of the name
        const bool plain = !key.isEmpty() && std::all_of(key.cbegin(), key.cend(), [](QChar c) {
            return (c >= u'0' && c <= u'9') || (c >= u'a' && c <= u'f');
        });
        // The mark keeps a hashed id from ever equalling a plain one; only a tail of the whole id shows it
        ids.append(plain
                       ? key
                       : QLatin1Char('#')
                             + QString::fromLatin1(QCryptographicHash::hash(
                                                       (key.isEmpty() ? names.at(i) : key).toUtf8(),
                                                       QCryptographicHash::Sha256)
                                                       .toHex()));
    }
    const auto usersOf = [&ids](const QList<qsizetype> &group) {
        QSet<QString> users;
        for (const qsizetype i : group)
            users.insert(ids.at(i));
        return users;
    };
    // The length of each entry's tail, 0 for none
    QList<qsizetype> lengths(count, 0);
    for (const QList<qsizetype> &group : lookAlikeGroups(shown)) {
        const qsizetype users = usersOf(group).size();
        if (users < 2)
            continue;
        qsizetype longest = 0;
        for (const qsizetype i : group)
            longest = std::max(longest, ids.at(i).size());
        qsizetype length = kDistinguisherChars;
        while (length < longest) {
            QSet<QString> ends;
            for (const qsizetype i : group)
                ends.insert(ids.at(i).right(length));
            if (ends.size() == users)
                break;
            length *= 2;
        }
        for (const qsizetype i : group)
            lengths[i] = length;
    }
    const auto tailOf = [&](qsizetype i) {
        return lengths.at(i) > 0 ? ids.at(i).right(lengths.at(i)) : QString();
    };
    // A tail can make a label look like another one (a user really named "Anna (3f2a)", or "Аnna (3f2a)" with a Cyrillic "А"): those entries get a longer tail, or their first, until none changes; it ends, as a tail has a handful of lengths, and with no two users alike, as whole keys differ in a character after "(" and no two hexadecimal digits look alike
    for (bool lengthened = true; lengthened;) {
        lengthened = false;
        QStringList labels;
        for (qsizetype i = 0; i < count; ++i)
            labels.append(shown.at(i).isEmpty() ? QString() : label(shown.at(i), tailOf(i)));
        for (const QList<qsizetype> &group : lookAlikeGroups(labels)) {
            if (usersOf(group).size() < 2)
                continue;
            for (const qsizetype i : group) {
                if (lengths.at(i) > 0 && lengths.at(i) >= ids.at(i).size())
                    continue;
                lengths[i] = lengths.at(i) == 0 ? kDistinguisherChars : lengths.at(i) * 2;
                lengthened = true;
            }
        }
    }
    QStringList tails;
    for (qsizetype i = 0; i < count; ++i)
        tails.append(tailOf(i));
    return tails;
}

QStringList distinctDisplayNames(const QStringList &names, const QStringList &keys)
{
    const QStringList tails = nameDistinguishers(names, keys);
    QStringList labels;
    for (qsizetype i = 0; i < names.size(); ++i)
        labels.append(label(displayName(names.at(i)), tails.at(i)));
    return labels;
}

} // namespace Kinefin
