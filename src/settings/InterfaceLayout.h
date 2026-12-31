// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Apart from SettingDefinitions.h, whose KLazyLocalizedString brings the i18n macros of TRANSLATION_DOMAIN: included before KLocalizedQmlContext they expand its method declarations
namespace Kinefin {
// The layout of this run (the "Interface Layout" setting, resolved at startup), which picks the default of the few settings that have a different one on a TV
enum class InterfaceLayout { Desktop, Tv };
} // namespace Kinefin
