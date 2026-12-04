#pragma once

#include <array>
#include <cmath>

namespace ott
{

constexpr float kLowMidCutoffHz  = 88.3f;
constexpr float kMidHighCutoffHz = 2500.0f;

/**
 * Cytomic trapezoidal State Variable Filter (matching FUN_18000b5c0 / FUN_18000b640).
 */
class CytomicSvf
{
public:
    void prepare (double newSampleRate, float fc, float q) noexcept
    {
        sampleRate = static_cast<float> (newSampleRate);
        ic1eq = 0.0f;
        ic2eq = 0.0f;
        lastInput = 0.0f;
        v1 = 0.0f;
        v2 = 0.0f;
        v3 = 0.0f;

        constexpr double kPi = 3.14159265358979323846;
        g = static_cast<float> (std::tan (static_cast<double> (fc) * kPi / static_cast<double> (sampleRate)));
        k = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = a1 * g;
        a3 = a2 * g;
    }

    void reset() noexcept
    {
        ic1eq = 0.0f;
        ic2eq = 0.0f;
        lastInput = 0.0f;
        v1 = 0.0f;
        v2 = 0.0f;
        v3 = 0.0f;
    }

    inline void tick (float x) noexcept
    {
        lastInput = x;
        v3 = x - ic2eq;
        v1 = a1 * ic1eq + a2 * v3;
        v2 = ic2eq + a2 * ic1eq + a3 * v3;
        ic1eq = 2.0f * v1 - ic1eq;
        ic2eq = 2.0f * v2 - ic2eq;
    }

    inline float getLP() const noexcept { return v2; }
    inline float getHP() const noexcept { return lastInput - k * v1 - v2; }

private:
    float g = 0.0f;
    float k = 0.70710678f;
    float ic1eq = 0.0f;
    float ic2eq = 0.0f;
    float a1 = 0.0f;
    float a2 = 0.0f;
    float a3 = 0.0f;
    float lastInput = 0.0f;
    float v1 = 0.0f;
    float v2 = 0.0f;
    float v3 = 0.0f;
    float sampleRate = 44100.0f;
};

/**
 * 4th-order Linkwitz-Riley IIR crossover pair (matching FIL_Linkwitz_Riley4, FUN_18000ad60).
 * Uses exact binary bilinear transform formulation in double precision and produces both
 * phase-coherent LP4 and HP4 outputs from a shared input delay line.
 */
class LinkwitzRiley4Pair
{
public:
    void prepare (double newSampleRate, float fc) noexcept
    {
        sampleRate = newSampleRate;
        reset();

        constexpr double kApproxPi = 22.0 / 7.0;
        const double sqrt2 = std::sqrt (2.0);
        const double wc = static_cast<double> (fc) * (2.0 * kApproxPi);
        const double wc2 = wc * wc;
        const double wc4 = wc2 * wc2;

        const double k = wc / std::tan ((static_cast<double> (fc) * kApproxPi) / sampleRate);
        const double k2 = k * k;
        const double k4 = k2 * k2;

        const double k3WcSqrt2 = k2 * k * wc * sqrt2;
        const double kWc3Sqrt2 = wc2 * wc * sqrt2 * k;

        const double denom = 2.0 * kWc3Sqrt2 + 4.0 * wc2 * k2 + k4 + 2.0 * k3WcSqrt2 + wc4;

        a1 = (((kWc3Sqrt2 + wc4) - k4) - k3WcSqrt2) * 4.0 / denom;
        a2 = (6.0 * wc4 - 8.0 * wc2 * k2 + 6.0 * k4) / denom;
        a3 = (((wc4 - kWc3Sqrt2) + k3WcSqrt2) - k4) * 4.0 / denom;
        a4 = ((((k4 - 2.0 * kWc3Sqrt2) + wc4) - 2.0 * k3WcSqrt2) + 4.0 * wc2 * k2) / denom;

        lpB0 = wc4 / denom;
        lpB1 = (4.0 * wc4) / denom;
        lpB2 = (6.0 * wc4) / denom;

        hpB0 = k4 / denom;
        hpB1 = (-4.0 * k4) / denom;
        hpB2 = (6.0 * k4) / denom;
    }

    void reset() noexcept
    {
        xHistory.fill (0.0);
        yLpHistory.fill (0.0);
        yHpHistory.fill (0.0);
    }

    inline void process (double input, double& outLP, double& outHP) noexcept
    {
        const double x1 = xHistory[0];
        const double x2 = xHistory[1];
        const double x3 = xHistory[2];
        const double x4 = xHistory[3];

        xHistory[3] = x3;
        xHistory[2] = x2;
        xHistory[1] = x1;
        xHistory[0] = input;

        outLP = computeSection (input, x1, x2, x3, x4, lpB0, lpB1, lpB2, yLpHistory);
        outHP = computeSection (input, x1, x2, x3, x4, hpB0, hpB1, hpB2, yHpHistory);
    }

private:
    inline double computeSection (double x0, double x1, double x2, double x3, double x4,
                                  double b0, double b1, double b2,
                                  std::array<double, 4>& y) const noexcept
    {
        const double out =
            (x0 * b0 + x1 * b1 + x2 * b2 + x3 * b1 + x4 * b0)
            - y[0] * a1 - y[1] * a2 - y[2] * a3 - y[3] * a4;

        y[3] = y[2];
        y[2] = y[1];
        y[1] = y[0];
        y[0] = out;
        return out;
    }

    double sampleRate = 44100.0;

    double a1 = 0.0, a2 = 0.0, a3 = 0.0, a4 = 0.0;
    double lpB0 = 0.0, lpB1 = 0.0, lpB2 = 0.0;
    double hpB0 = 0.0, hpB1 = 0.0, hpB2 = 0.0;

    std::array<double, 4> xHistory {};
    std::array<double, 4> yLpHistory {};
    std::array<double, 4> yHpHistory {};
};

/**
 * Dual-topology 3-band stereo crossover matching OTTProcessor (SVF default or Clean XOV LR4).
 */
class CrossoverSection
{
public:
    void prepare (double effectiveSampleRate) noexcept
    {
        // OTT passes Q = 1 / sqrt(2) (Butterworth) -> SVF damping k = 1 / Q = sqrt(2)
        const float svfQ = 1.0f / std::sqrt (2.0f);

        for (int i = 0; i < 16; ++i)
        {
            const float fc = (i < 8) ? kLowMidCutoffHz : kMidHighCutoffHz;
            svf[static_cast<size_t> (i)].prepare (effectiveSampleRate, fc, svfQ);
        }

        lrLowMid[0].prepare (effectiveSampleRate, kLowMidCutoffHz);
        lrLowMid[1].prepare (effectiveSampleRate, kLowMidCutoffHz);
        lrMidHigh[0].prepare (effectiveSampleRate, kMidHighCutoffHz);
        lrMidHigh[1].prepare (effectiveSampleRate, kMidHighCutoffHz);
    }

    void reset() noexcept
    {
        for (auto& f : svf)
            f.reset();
        for (auto& f : lrLowMid)
            f.reset();
        for (auto& f : lrMidHigh)
            f.reset();
    }

    inline void processSample (float scaledL, float scaledR, float wetPreScale, bool cleanXov,
                               double& lowL, double& lowR,
                               double& midL, double& midR,
                               double& highL, double& highR) noexcept
    {
        if (! cleanXov)
        {
            // Indices matching OTT.vst3: [0..3]=88.3Hz LP, [4..7]=88.3Hz HP, [8..11]=2500Hz LP, [12..15]=2500Hz HP
            svf[0].tick (scaledL);
            svf[1].tick (scaledR);
            svf[2].tick (svf[0].getLP());
            svf[3].tick (svf[1].getLP());
            lowL = static_cast<double> (svf[2].getLP() * wetPreScale);
            lowR = static_cast<double> (svf[3].getLP() * wetPreScale);

            svf[4].tick (scaledL);
            svf[5].tick (scaledR);
            svf[6].tick (svf[4].getHP());
            svf[7].tick (svf[5].getHP());
            const float midHighL = svf[6].getHP();
            const float midHighR = svf[7].getHP();

            svf[8].tick (midHighL);
            svf[9].tick (midHighR);
            svf[10].tick (svf[8].getLP());
            svf[11].tick (svf[9].getLP());
            midL = static_cast<double> (svf[10].getLP() * wetPreScale);
            midR = static_cast<double> (svf[11].getLP() * wetPreScale);

            svf[12].tick (midHighL);
            svf[13].tick (midHighR);
            svf[14].tick (svf[12].getHP());
            svf[15].tick (svf[13].getHP());
            highL = static_cast<double> (svf[14].getHP() * wetPreScale);
            highR = static_cast<double> (svf[15].getHP() * wetPreScale);
        }
        else
        {
            double lowRawL = 0.0, midHighRawL = 0.0;
            double lowRawR = 0.0, midHighRawR = 0.0;
            lrLowMid[0].process (static_cast<double> (scaledL), lowRawL, midHighRawL);
            lrLowMid[1].process (static_cast<double> (scaledR), lowRawR, midHighRawR);

            lowL = static_cast<double> (static_cast<float> (lowRawL) * wetPreScale);
            lowR = static_cast<double> (static_cast<float> (lowRawR) * wetPreScale);

            double midRawL = 0.0, highRawL = 0.0;
            double midRawR = 0.0, highRawR = 0.0;
            lrMidHigh[0].process (static_cast<double> (static_cast<float> (midHighRawL)), midRawL, highRawL);
            lrMidHigh[1].process (static_cast<double> (static_cast<float> (midHighRawR)), midRawR, highRawR);

            midL  = static_cast<double> (static_cast<float> (midRawL) * wetPreScale);
            midR  = static_cast<double> (static_cast<float> (midRawR) * wetPreScale);
            highL = static_cast<double> (static_cast<float> (highRawL) * wetPreScale);
            highR = static_cast<double> (static_cast<float> (highRawR) * wetPreScale);
        }
    }

private:
    std::array<CytomicSvf, 16> svf;
    std::array<LinkwitzRiley4Pair, 2> lrLowMid;
    std::array<LinkwitzRiley4Pair, 2> lrMidHigh;
};

} // namespace ott
