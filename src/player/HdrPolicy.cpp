// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "player/HdrPolicy.h"

#include <algorithm>
#include <cmath>

namespace Kinefin {
namespace {
// The range of the image description's luminances and of mpv's `target-peak`
constexpr double MaxLuminance = 10000.0;
constexpr double MinTargetPeak = 10.0;
// The protocol sends the minimum luminances in 0.0001 cd/m² and the others in whole cd/m²
constexpr double MinLuminanceUnit = 10000.0;

// The minimum luminance as the protocol sees it, in 0.0001 cd/m²
uint32_t minimumUnits(double luminance)
{
    return static_cast<uint32_t>(std::lround(luminance * MinLuminanceUnit));
}

std::optional<double> outputPeak(const HdrOutputInfo &output)
{
    std::optional<double> peak = output.targetMaxLum;
    if (!peak && !output.pqTransfer)
        peak = output.maxLum;
    if (!peak || !std::isfinite(*peak) || *peak <= 0)
        return std::nullopt;
    return peak;
}

// The minimum is rounded as the protocol sees it. create() raises invalid_luminance, a protocol error that ends the connection, for a max_cll not above that minimum: the headroom gate keeps the target peak at 304 cd/m² or more, above any minimum that is sent
HdrSurfaceDescription describeSurface(double outputMin, int targetPeak)
{
    HdrSurfaceDescription description;
    // An output minimum at or above the reference white would make set_luminances invalid: it counts as 0
    if (std::isfinite(outputMin) && outputMin > 0 && outputMin < PqReferenceWhite
        && minimumUnits(outputMin) < PqReferenceWhite * MinLuminanceUnit)
        description.minLum = minimumUnits(outputMin) / MinLuminanceUnit;
    description.maxCll = static_cast<uint32_t>(targetPeak);
    return description;
}

bool isHdrRangeType(const QString &rangeType)
{
    if (rangeType == QLatin1String("DOVIWithSDR"))
        return false;
    return rangeType == QLatin1String("HDR") || rangeType.startsWith(QLatin1String("HDR10"))
           || rangeType == QLatin1String("HLG") || rangeType.startsWith(QLatin1String("DOVI"));
}
} // namespace

HdrDecision decideHdr(const HdrInputs &inputs)
{
    HdrDecision decision;
    const auto off = [&decision](HdrReason reason) {
        decision.reason = reason;
        return decision;
    };
    const HdrCompositorSupport &compositor = inputs.compositor;
    if (!inputs.buildSupported)
        return off(HdrReason::NotBuilt);
    if (!compositor.parametric || !compositor.setLuminances || !compositor.pq || !compositor.bt2020)
        return off(HdrReason::NoCompositorSupport);
    if (!inputs.settingAuto)
        return off(HdrReason::SettingOff);
    if (inputs.casting)
        return off(HdrReason::Casting);
    if (!inputs.mainView)
        return off(HdrReason::NotMainView);
    if (!inputs.videoIsHdr)
        return off(HdrReason::NotHdrVideo);
    const std::optional<double> peak = outputPeak(inputs.output);
    const double reference = inputs.output.refLum;
    if (!inputs.output.known || !peak || !std::isfinite(reference) || reference <= 0)
        return off(HdrReason::NoOutputInfo);
    if (*peak / reference < MinHdrHeadroom)
        return off(HdrReason::LowHeadroom);
    if (inputs.failed)
        return off(HdrReason::Failed);
    decision.on = true;
    decision.reason = HdrReason::On;
    // Rounded down: the description's max_cll is this value, and KWin tone maps once max_cll * reference / 203 exceeds the peak by 0.1 %
    decision.targetPeak = static_cast<int>(
        std::clamp(std::floor(*peak * PqReferenceWhite / reference), MinTargetPeak, MaxLuminance));
    decision.description = describeSurface(inputs.output.minLum, decision.targetPeak);
    return decision;
}

bool videoIsHdr(const QString &mpvGamma, const QString &serverRangeType, bool serverHintUsable)
{
    if (!mpvGamma.isEmpty() && mpvGamma != QLatin1String("auto"))
        return mpvGamma == QLatin1String("pq") || mpvGamma == QLatin1String("hlg");
    return serverHintUsable && isHdrRangeType(serverRangeType);
}
} // namespace Kinefin
