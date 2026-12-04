#pragma once

#include "OTTParameters.h"
#include "CrossoverFilters.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace ott
{

/**
 * One-pole parameter smoother matching OTTProcessor (coeff = 44100 / (sr * 300 + 44100)).
 */
class ParamSmoother
{
public:
    void prepare (float effectiveSampleRate) noexcept
    {
        coeff = 44100.0f / (effectiveSampleRate * 300.0f + 44100.0f);
    }

    void snap (float value) noexcept
    {
        current = value;
    }

    inline float process (float target) noexcept
    {
        current += (target - current) * coeff;
        return current;
    }

    float getCurrent() const noexcept { return current; }

private:
    float current = 0.0f;
    float coeff = 0.003322f;
};

/**
 * Per-band upward/downward RMS compressor with 2-sample lookahead
 * (matching chunkware_simple::SimpleCompRms + OTTProcessor loop in OTT.vst3).
 */
class BandCompressor
{
public:
    void prepare (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate;
        rmsCoeff = std::exp (-1000.0 / (10.0 * sampleRate));
        lastAttackMs = -1.0;
        lastReleaseMs = -1.0;
        reset();
    }

    void reset() noexcept
    {
        rmsSq = 1.0e-25;
        envDb = -96.0;
        lastGainLin = 1.0;
        delayL.fill (0.0);
        delayR.fill (0.0);
        delayIdx = 0;
    }

    void setParameters (double attackMs, double releaseMs,
                        double newDnThreshDb, double newDnRatioSlope,
                        double newUpThreshDb, double newUpStrength) noexcept
    {
        if (attackMs != lastAttackMs)
        {
            lastAttackMs = attackMs;
            attackCoeff = static_cast<float> (std::exp (-1000.0 / (attackMs * sampleRate)));
        }

        if (releaseMs != lastReleaseMs)
        {
            lastReleaseMs = releaseMs;
            releaseCoeff = static_cast<float> (std::exp (-1000.0 / (releaseMs * sampleRate)));
        }

        dnThreshDb = newDnThreshDb;
        dnRatioSlope = newDnRatioSlope;
        upThreshDb = newUpThreshDb;
        upStrength = newUpStrength;
    }

    inline void processSample (double detectL, double detectR, double& ioL, double& ioR) noexcept
    {
        const double delayedL = delayL[delayIdx];
        const double delayedR = delayR[delayIdx];
        delayL[delayIdx] = ioL;
        delayR[delayIdx] = ioR;
        delayIdx ^= 1u;

        const double sq = detectL * detectL + detectR * detectR + 1.0e-25;
        rmsSq = (rmsSq - sq) * rmsCoeff + sq;
        const double rmsLin = std::abs (std::sqrt (std::max (0.0, rmsSq)));

        const double prevEnvLin = std::exp (envDb * kLn10Over20);
        const double nextEnvLin = (rmsLin > prevEnvLin)
            ? (prevEnvLin + static_cast<double> (attackCoeff) * (rmsLin - prevEnvLin))
            : (static_cast<double> (releaseCoeff) * prevEnvLin);

        envDb = (nextEnvLin >= 1.0e-10)
            ? (std::log (nextEnvLin) * k20OverLn10)
            : -1000.0;

        const double keyDb = (nextEnvLin > 1.0e-25)
            ? (std::log (nextEnvLin) * k20OverLn10)
            : -500.0;

        if (keyDb > dnThreshDb)
        {
            const double over = keyDb - dnThreshDb;
            double g = std::exp ((dnRatioSlope - 1.0) * over * kLn10Over20);
            if (g < 0.01)
                g = 0.01;
            lastGainLin = g;
            ioL = delayedL * g;
            ioR = delayedR * g;
        }
        else if (keyDb < upThreshDb && keyDb > -496.0)
        {
            const double under = upThreshDb - keyDb;
            const double boostDb = std::min (under * upStrength, 36.0);
            const double g = std::exp (boostDb * kLn10Over20);
            lastGainLin = g;
            ioL = delayedL * g;
            ioR = delayedR * g;
        }
        else
        {
            ioL = delayedL;
            ioR = delayedR;
        }
    }

    double getEnvDb() const noexcept { return envDb; }
    double getLastGainLin() const noexcept { return lastGainLin; }

private:
    double sampleRate = 44100.0;
    double rmsCoeff = 0.997735;
    double rmsSq = 1.0e-25;
    double envDb = -96.0;
    double lastGainLin = 1.0;

    float attackCoeff = 0.99f;
    float releaseCoeff = 0.999f;
    double lastAttackMs = -1.0;
    double lastReleaseMs = -1.0;

    double dnThreshDb = -33.8;
    double dnRatioSlope = 0.001;
    double upThreshDb = -40.8;
    double upStrength = 0.75;

    std::array<double, 2> delayL {};
    std::array<double, 2> delayR {};
    unsigned delayIdx = 0;
};

/**
 * Full 3-band upward/downward OTT DSP engine matching OTTProcessor::processReplacing.
 */
class OTTEngine
{
public:
    void prepare (double hostSampleRate, const std::array<float, kNumParams>& params) noexcept
    {
        const double effectiveSr = (hostSampleRate < 44000.0) ? 44100.0 : hostSampleRate;
        const float srFloat = static_cast<float> (effectiveSr);

        crossover.prepare (effectiveSr);
        for (auto& comp : bands)
            comp.prepare (effectiveSr);

        depthSmoother.prepare (srFloat);
        inGainSmoother.prepare (srFloat);
        outGainSmoother.prepare (srFloat);

        depthSmoother.snap (params[kDepth]);
        inGainSmoother.snap (ioGainNormToLinear (params[kInGain]));
        outGainSmoother.snap (ioGainNormToLinear (params[kOutGain]));

        updateParameters (params);
    }

    void reset() noexcept
    {
        crossover.reset();
        for (auto& comp : bands)
            comp.reset();
    }

    void updateParameters (const std::array<float, kNumParams>& params) noexcept
    {
        struct BandSpec
        {
            float attMult;
            float relMult;
            double dnOffset;
            double upOffset;
            float dnSlopeAmount;
            int threshIdx;
            int bypUpIdx;
            int bypDnIdx;
        };

        static constexpr std::array<BandSpec, 3> specs {{
            { 47.8f, 282.0f, 33.8, 40.8, 0.999f, kThreshL, kBypUpwdL, kBypDnwdL },
            { 22.4f, 282.0f, 30.2, 41.8, 0.99f,  kThreshM, kBypUpwdM, kBypDnwdM },
            { 13.5f, 132.0f, 35.5, 40.8, 0.99f,  kThreshH, kBypUpwdH, kBypDnwdH }
        }};

        const float timeScale = std::max (0.01f, timeNormToMultiplier (params[kTime]));
        const float attBaseMs = timeScale * 0.15f;
        const float relBaseMs = timeScale * 0.25f;
        const float depth = params[kDepth];
        const float upStrgthEff = depth * params[kUpwdStrgth] * 1.5f;
        const float dnStrgthEff = std::clamp (depth * 2.0f * params[kDnwdStrgth], 0.0f, 1.0f);

        for (size_t b = 0; b < 3; ++b)
        {
            const auto& s = specs[b];
            const double threshOffset = (static_cast<double> (params[s.threshIdx]) - 0.5) * 48.0;
            const double dnSlope = (params[s.bypDnIdx] > 0.5f)
                ? 1.0
                : static_cast<double> (1.0f - dnStrgthEff * s.dnSlopeAmount);
            const double upStr = (params[s.bypUpIdx] > 0.5f)
                ? 0.0
                : static_cast<double> (upStrgthEff);

            bands[b].setParameters (
                static_cast<double> (attBaseMs * s.attMult),
                static_cast<double> (relBaseMs * s.relMult),
                threshOffset - s.dnOffset,
                dnSlope,
                threshOffset - s.upOffset,
                upStr);
        }

        targetDepth = depth;
        targetInGain = ioGainNormToLinear (params[kInGain]);
        targetOutGain = ioGainNormToLinear (params[kOutGain]);
        cleanXov = params[kCleanXov] > 0.5f;
        bandGain[0] = params[kGainL] * 2.0f;
        bandGain[1] = params[kGainM] * 2.0f;
        bandGain[2] = params[kGainH] * 2.0f;
    }

    inline void processStereoSample (float inL, float inR, float& outL, float& outR) noexcept
    {
        const float depthSmoothed = depthSmoother.process (targetDepth);
        const float inGain = inGainSmoother.process (targetInGain);
        const float outGain = outGainSmoother.process (targetOutGain);
        const float wetPre = depthSmoothed * 0.52f + 1.0f;

        double lowL = 0.0, lowR = 0.0;
        double midL = 0.0, midR = 0.0;
        double highL = 0.0, highR = 0.0;

        crossover.processSample (inL * inGain, inR * inGain, wetPre, cleanXov,
                                 lowL, lowR, midL, midR, highL, highR);

        double compLowL = lowL, compLowR = lowR;
        double compMidL = midL, compMidR = midR;
        double compHighL = highL, compHighR = highR;

        bands[0].processSample (lowL, lowR, compLowL, compLowR);
        bands[1].processSample (midL, midR, compMidL, compMidR);
        bands[2].processSample (highL, highR, compHighL, compHighR);

        const double scaleLH = static_cast<double> (depthSmoothed * 2.2730469703674316f + 1.0f);
        const double scaleM  = static_cast<double> (depthSmoothed * 0.927524983882904f + 1.0f);

        const double mixL = scaleLH * static_cast<double> (bandGain[0]);
        const double mixM = scaleM  * static_cast<double> (bandGain[1]);
        const double mixH = scaleLH * static_cast<double> (bandGain[2]);

        const double sumL = compLowL * mixL + compMidL * mixM + compHighL * mixH;
        const double sumR = compLowR * mixL + compMidR * mixM + compHighR * mixH;

        outL = static_cast<float> (sumL * static_cast<double> (outGain));
        outR = static_cast<float> (sumR * static_cast<double> (outGain));
    }

    float getBandMeterRmsLin (size_t b) const noexcept
    {
        return static_cast<float> (std::exp (bands[b].getEnvDb() * kLn10Over20)) * bandGain[b];
    }

    float getBandGainReductionLin (size_t b) const noexcept
    {
        return static_cast<float> (bands[b].getLastGainLin());
    }

private:
    CrossoverSection crossover;
    std::array<BandCompressor, 3> bands;

    ParamSmoother depthSmoother;
    ParamSmoother inGainSmoother;
    ParamSmoother outGainSmoother;

    float targetDepth = 1.0f;
    float targetInGain = 1.0f;
    float targetOutGain = 1.0f;
    bool cleanXov = false;
    std::array<float, 3> bandGain {{ 1.0f, 1.0f, 1.0f }};
};

} // namespace ott
