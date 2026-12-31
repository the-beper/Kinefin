// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "settings/InterfaceLayout.h"

#include <QList>
#include <QString>
#include <QVariant>
#include <KLazyLocalizedString>

namespace Kinefin {
// One client setting: the section and key are upstream's (`audio` / `passthrough.dts-hd`), the default and the closed value list are its own. The table is the only place that lists them; tests/test_settings_parity.cpp checks it against docs/settings.md
struct SettingDefinition {
    enum class Type { Bool, Int, Double, String };
    struct Option {
        QVariant value;
        KLazyLocalizedString label;
    };

    QString section;
    QString key;
    Type type{};
    QVariant defaultValue;
    // Closed list: a stored value outside it falls back to the default. Empty: any value of the type (a double also needs min <= value <= max)
    QList<Option> options;
    double min = 0;
    double max = 0;
    // Hidden (upstream's choice, or a setting nothing reads yet): stored, never shown or settable from the UI
    bool hidden = false;
    // A string with line breaks, e.g. `other_conf`
    bool multiline = false;
    KLazyLocalizedString label;
    // The heading of the card the setting sits in on the Settings page; empty for a section that is one card. The visible rows of a group are consecutive in the table
    KLazyLocalizedString group;
    // Shown but not settable, with the reason in its description
    bool disabled = false;
    // The default in the TV layout; invalid means the same as `defaultValue`. Last member, so the table entries that omit it still compile
    QVariant tvDefaultValue{};

    [[nodiscard]] QVariant defaultFor(InterfaceLayout layout) const
    {
        return layout == InterfaceLayout::Tv && tvDefaultValue.isValid() ? tvDefaultValue
                                                                         : defaultValue;
    }
};

[[nodiscard]] const QList<SettingDefinition> &settingDefinitions();
[[nodiscard]] const SettingDefinition *findSetting(const QString &section, const QString &key);
// Converts `value` to the definition's type, or an invalid QVariant when it does not fit its type or its option list
[[nodiscard]] QVariant validatedSettingValue(const SettingDefinition &definition,
                                             const QVariant &value);
} // namespace Kinefin
