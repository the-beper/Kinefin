// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// When the HDR output path is on, the mpv target it asks for and the image description it gives the compositor
#include "player/HdrPolicy.h"

#include <QtTest/QtTest>

using Kinefin::HdrInputs;
using Kinefin::HdrReason;

namespace {
// Everything a path that is on needs: a 600 cd/m2 output with 200 cd/m2 reference white
HdrInputs hdrReady()
{
    HdrInputs in;
    in.buildSupported = true;
    in.compositor.parametric = true;
    in.compositor.setLuminances = true;
    in.compositor.pq = true;
    in.compositor.bt2020 = true;
    in.settingAuto = true;
    in.mainView = true;
    in.casting = false;
    in.videoIsHdr = true;
    in.output.known = true;
    in.output.minLum = 0.005;
    in.output.maxLum = 400;
    in.output.refLum = 200;
    in.output.targetMaxLum = 600;
    return in;
}

HdrInputs withOutput(double targetMax, double ref)
{
    HdrInputs in = hdrReady();
    in.output.targetMaxLum = targetMax;
    in.output.refLum = ref;
    return in;
}
} // namespace

class TestHdrPolicy : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void readyInputsTurnItOn()
    {
        const Kinefin::HdrDecision d = Kinefin::decideHdr(hdrReady());
        QVERIFY(d.on);
        QCOMPARE(d.reason, HdrReason::On);
    }

    void lowHeadroomStaysSdr()
    {
        const Kinefin::HdrDecision d = Kinefin::decideHdr(withOutput(400, 390));
        QVERIFY(!d.on);
        QCOMPARE(d.reason, HdrReason::LowHeadroom);
    }

    void headroomAboveThreshold()
    {
        const Kinefin::HdrDecision d = Kinefin::decideHdr(withOutput(600, 200));
        QVERIFY(d.on);
        QCOMPARE(d.reason, HdrReason::On);
        // The threshold itself counts as enough (inferred: the design says "at least")
        QVERIFY(Kinefin::decideHdr(withOutput(300, 200)).on);
        QVERIFY(!Kinefin::decideHdr(withOutput(299, 200)).on);
    }

    void targetLuminanceIsPeak()
    {
        // A PQ output description without a target says nothing about the panel: stays SDR
        HdrInputs pq = hdrReady();
        pq.output.targetMaxLum.reset();
        pq.output.pqTransfer = true;
        pq.output.maxLum = 10000;
        const Kinefin::HdrDecision d = Kinefin::decideHdr(pq);
        QVERIFY(!d.on);
        QCOMPARE(d.reason, HdrReason::NoOutputInfo);
        // Not PQ: the output's maxLum is the peak
        HdrInputs gamma = hdrReady();
        gamma.output.targetMaxLum.reset();
        gamma.output.pqTransfer = false;
        gamma.output.maxLum = 600;
        QVERIFY(Kinefin::decideHdr(gamma).on);
        // A target wins over maxLum
        HdrInputs both = withOutput(400, 390);
        both.output.maxLum = 1000;
        QCOMPARE(Kinefin::decideHdr(both).reason, HdrReason::LowHeadroom);
    }

    void targetPeakScaling()
    {
        QCOMPARE(Kinefin::decideHdr(withOutput(600, 200)).targetPeak, 609);
        QCOMPARE(Kinefin::decideHdr(withOutput(1000, 203)).targetPeak, 1000);
        // Rounded down: 845.8
        QCOMPARE(Kinefin::decideHdr(withOutput(1000, 240)).targetPeak, 845);
        // Clamped to what mpv accepts
        const Kinefin::HdrDecision high = Kinefin::decideHdr(withOutput(6000, 100));
        QVERIFY(high.on);
        QCOMPARE(high.targetPeak, 10000);
        // No usable reference white: off, whatever the peak
        for (const double ref : {0.0, -5.0}) {
            const Kinefin::HdrDecision d = Kinefin::decideHdr(withOutput(600, ref));
            QVERIFY(!d.on);
            QCOMPARE(d.reason, HdrReason::NoOutputInfo);
        }
    }

    void unknownOutputIsNoInfo()
    {
        HdrInputs in = hdrReady();
        in.output.known = false;
        const Kinefin::HdrDecision d = Kinefin::decideHdr(in);
        QVERIFY(!d.on);
        QCOMPARE(d.reason, HdrReason::NoOutputInfo);
    }

    void descriptionPqBt2020Ref203()
    {
        const Kinefin::HdrDecision d = Kinefin::decideHdr(hdrReady());
        QVERIFY(d.on);
        QCOMPARE(d.description.minLum, 0.005);
        QCOMPARE(d.description.maxLum, uint32_t(10000));
        QCOMPARE(d.description.refLum, uint32_t(203));
        QVERIFY(d.description.maxCll);
        QCOMPARE(*d.description.maxCll, uint32_t(d.targetPeak));
    }

    // KWin tone maps a surface whose max_cll, scaled from the 203 cd/m² reference white to the output's, exceeds the output's peak by 0.1 %: mpv's picture, already tone mapped to the target peak, must stay below that
    void maxCllNeverAboveTheOutputPeak()
    {
        for (const double peak : {300.0, 400.0, 600.0, 799.6, 1000.0, 1499.5, 4000.0}) {
            for (const double ref : {80.0, 100.0, 199.9, 200.0, 203.4, 250.0}) {
                const Kinefin::HdrDecision d = Kinefin::decideHdr(withOutput(peak, ref));
                if (!d.on)
                    continue;
                const QByteArray what = QByteArray::number(peak) + '/' + QByteArray::number(ref);
                QVERIFY2(d.description.maxCll, what.constData());
                QVERIFY2(*d.description.maxCll == uint32_t(d.targetPeak), what.constData());
                // Up to floating-point error: 799.6 * 203 / 199.9 is 812 exactly
                QVERIFY2(*d.description.maxCll * ref / 203.0 <= peak * (1 + 1e-9),
                         what.constData());
                // Rounded down, not lower
                QVERIFY2(d.targetPeak == 10000 || (*d.description.maxCll + 1) * ref / 203.0 > peak,
                         what.constData());
                // Above the minimum luminance, or the compositor ends the connection
                QVERIFY2(*d.description.maxCll > d.description.minLum, what.constData());
            }
        }
        // The lowest headroom that turns the path on still gives a target well above any minimum sent
        QCOMPARE(Kinefin::decideHdr(withOutput(300, 200)).targetPeak, 304);
    }

    // The minimum in the description is the rounded one the protocol compares
    void descriptionHoldsTheRoundedMinimum()
    {
        HdrInputs in = hdrReady();
        in.output.minLum = 0.00123456;
        const Kinefin::HdrDecision d = Kinefin::decideHdr(in);
        QVERIFY(d.on);
        QCOMPARE(d.description.minLum, 0.0012);
        // A minimum at or above the reference white would make the description invalid
        in.output.minLum = 250;
        QCOMPARE(Kinefin::decideHdr(in).description.minLum, 0.0);
    }

    void missingFeatureUnavailable()
    {
        HdrInputs notBuilt = hdrReady();
        notBuilt.buildSupported = false;
        QCOMPARE(Kinefin::decideHdr(notBuilt).reason, HdrReason::NotBuilt);
        QVERIFY(!Kinefin::decideHdr(notBuilt).on);

        const auto missing = [](auto clear) {
            HdrInputs in = hdrReady();
            clear(in.compositor);
            return Kinefin::decideHdr(in);
        };
        for (const Kinefin::HdrDecision &d :
             {missing([](Kinefin::HdrCompositorSupport &c) { c.parametric = false; }),
              missing([](Kinefin::HdrCompositorSupport &c) { c.setLuminances = false; }),
              missing([](Kinefin::HdrCompositorSupport &c) { c.pq = false; }),
              missing([](Kinefin::HdrCompositorSupport &c) { c.bt2020 = false; })}) {
            QVERIFY(!d.on);
            QCOMPARE(d.reason, HdrReason::NoCompositorSupport);
        }
    }

    void gateOrder()
    {
        // Everything fails, then one gate after the other is satisfied in the documented order
        HdrInputs in;
        in.settingAuto = false;
        in.mainView = false;
        in.casting = true;
        in.failed = true;
        QCOMPARE(Kinefin::decideHdr(in).reason, HdrReason::NotBuilt);
        in.buildSupported = true;
        QCOMPARE(Kinefin::decideHdr(in).reason, HdrReason::NoCompositorSupport);
        in.compositor = hdrReady().compositor;
        QCOMPARE(Kinefin::decideHdr(in).reason, HdrReason::SettingOff);
        in.settingAuto = true;
        QCOMPARE(Kinefin::decideHdr(in).reason, HdrReason::Casting);
        in.casting = false;
        QCOMPARE(Kinefin::decideHdr(in).reason, HdrReason::NotMainView);
        in.mainView = true;
        QCOMPARE(Kinefin::decideHdr(in).reason, HdrReason::NotHdrVideo);
        in.videoIsHdr = true;
        QCOMPARE(Kinefin::decideHdr(in).reason, HdrReason::NoOutputInfo);
        in.output = withOutput(400, 390).output;
        QCOMPARE(Kinefin::decideHdr(in).reason, HdrReason::LowHeadroom);
        in.output = withOutput(600, 200).output;
        QCOMPARE(Kinefin::decideHdr(in).reason, HdrReason::Failed);
        in.failed = false;
        QCOMPARE(Kinefin::decideHdr(in).reason, HdrReason::On);
        QVERIFY(Kinefin::decideHdr(in).on);
    }

    void mpvGammaOverridesHint()
    {
        using Kinefin::videoIsHdr;
        // mpv's gamma decides once known
        QVERIFY(videoIsHdr(QStringLiteral("pq"), QStringLiteral("SDR"), true));
        QVERIFY(videoIsHdr(QStringLiteral("hlg"), QString(), false));
        QVERIFY(videoIsHdr(QStringLiteral("pq"), QStringLiteral("HDR10"), false));
        QVERIFY(!videoIsHdr(QStringLiteral("bt.1886"), QStringLiteral("HDR10"), true));
        QVERIFY(!videoIsHdr(QStringLiteral("srgb"), QStringLiteral("DOVIWithHDR10"), true));
        // Before that, the server's range type, on the routes that play the file as it is
        for (const QString &type :
             {QStringLiteral("HDR10"), QStringLiteral("HDR10Plus"), QStringLiteral("HLG"),
              QStringLiteral("DOVI"), QStringLiteral("DOVIWithHDR10"),
              QStringLiteral("DOVIWithHLG"), QStringLiteral("DOVIWithHDR10Plus")}) {
            QVERIFY2(videoIsHdr(QString(), type, true), qPrintable(type));
            // A transcode ignores it: the server may have tone mapped
            QVERIFY2(!videoIsHdr(QString(), type, false), qPrintable(type));
        }
        QVERIFY(!videoIsHdr(QString(), QStringLiteral("SDR"), true));
        // A Dolby Vision file with an SDR base layer shows SDR
        QVERIFY(!videoIsHdr(QString(), QStringLiteral("DOVIWithSDR"), true));
        // An mpv gamma that is not known yet leaves it to the hint
        QVERIFY(videoIsHdr(QStringLiteral("auto"), QStringLiteral("HDR10"), true));
        QVERIFY(!videoIsHdr(QString(), QString(), true));
        QVERIFY(!videoIsHdr(QString(), QStringLiteral("Unknown"), true));
    }
};

QTEST_GUILESS_MAIN(TestHdrPolicy)
#include "test_hdr_policy.moc"
