// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

#include <cstdint>
#include <optional>

namespace Kinefin {

// What the compositor's wp_color_manager_v1 offers: the HDR path needs all of it
struct HdrCompositorSupport {
    bool parametric = false;
    bool setLuminances = false;
    bool pq = false;
    bool bt2020 = false;
};

// The output's description from wp_color_management_output_v1 (KWin sends its blending colour: gamma22; HDR shows as targetMaxLum above refLum)
struct HdrOutputInfo {
    bool known = false;
    double minLum = 0;
    double maxLum = 0;
    double refLum = 0;
    std::optional<double> targetMaxLum;
    bool pqTransfer = false;
};

// mpv's video-params: gamma ("pq", "hlg" and so on) and primaries. The file's HDR metadata is left out, since the surface declares mpv's tone-mapped output instead
struct HdrVideoFacts {
    QString gamma;
    QString primaries;

    bool operator==(const HdrVideoFacts &) const = default;
};

struct HdrInputs {
    bool buildSupported = false;
    HdrCompositorSupport compositor;
    bool settingAuto = true;
    bool mainView = false;
    bool casting = false;
    bool videoIsHdr = false;
    HdrOutputInfo output;
    bool failed = false;
};

enum class HdrReason {
    On,
    NotBuilt,
    NoCompositorSupport,
    SettingOff,
    NotMainView,
    Casting,
    NotHdrVideo,
    NoOutputInfo,
    LowHeadroom,
    Failed
};

// The image description the surface declares, luminances in cd/m². `maxCll` is mpv's target peak: KWin tone maps a surface whose max_cll (else mastering maximum, else 10000 cd/m²) lies above the output's peak, which would compress mpv's already tone-mapped picture a second time
struct HdrSurfaceDescription {
    double minLum = 0;
    uint32_t maxLum = 10000;
    uint32_t refLum = 203;
    std::optional<uint32_t> maxCll;
};

struct HdrDecision {
    bool on = false;
    HdrReason reason = HdrReason::NotBuilt;
    // mpv's `target-peak` in cd/m², relative to the 203 cd/m² the description declares as reference white
    int targetPeak = 0;
    HdrSurfaceDescription description;
};

// The output peak over its reference white below which HDR would show no more than SDR does
inline constexpr double MinHdrHeadroom = 1.5;
// MP_REF_WHITE of mpv: what the PQ surface declares as reference white, and where mpv puts SDR white
inline constexpr double PqReferenceWhite = 203.0;

// Gates in this order: NotBuilt, NoCompositorSupport, SettingOff, Casting, NotMainView, NotHdrVideo, NoOutputInfo, LowHeadroom, Failed. The peak is `targetMaxLum` when present, else `maxLum` when the output is not PQ; the headroom is peak over `refLum` (a `refLum` of 0 or less, or no peak, is NoOutputInfo); `targetPeak` is `peak * 203 / refLum` rounded down and clamped to 10..10000, so that `maxCll * refLum / 203`, the maximum KWin compares with the peak, never exceeds it. The description takes the output's `minLum` (0.0001 cd/m² precision, 0 when 203 or more), 10000, 203 and `targetPeak` as `maxCll`; nothing of the file's metadata
[[nodiscard]] HdrDecision decideHdr(const HdrInputs &inputs);

// The one owner of "this video is HDR": mpv's gamma ("pq" or "hlg") once it is known, else the server's range type (HDR, HDR10, HDR10Plus, HLG, DOVI*, but not DOVIWithSDR) when `serverHintUsable` (Direct and Offline routes: a transcode's picture is not the source's)
[[nodiscard]] bool videoIsHdr(const QString &mpvGamma, const QString &serverRangeType,
                              bool serverHintUsable);
} // namespace Kinefin
