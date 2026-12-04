#pragma once

#include <JuceHeader.h>
#include <array>
#include <cmath>
#include <cstdio>

namespace ott
{

constexpr double kLn10Over20 = 0.11512925464970228;
constexpr double k20OverLn10 = 8.685889638065037;

enum ParamIndex
{
    kDepth = 0,
    kTime,
    kInGain,
    kOutGain,
    kCleanXov,
    kThreshL,
    kThreshM,
    kThreshH,
    kGainL,
    kGainM,
    kGainH,
    kBypUpwdL,
    kBypUpwdM,
    kBypUpwdH,
    kBypDnwdL,
    kBypDnwdM,
    kBypDnwdH,
    kUpwdStrgth,
    kDnwdStrgth,
    kBypass,
    kNumParams
};

namespace ParamIDs
{
    inline constexpr const char* depth      = "depth";
    inline constexpr const char* time       = "time";
    inline constexpr const char* inGain     = "in_gain";
    inline constexpr const char* outGain    = "out_gain";
    inline constexpr const char* cleanXov   = "clean_xov";
    inline constexpr const char* threshL    = "thresh_l";
    inline constexpr const char* threshM    = "thresh_m";
    inline constexpr const char* threshH    = "thresh_h";
    inline constexpr const char* gainL      = "gain_l";
    inline constexpr const char* gainM      = "gain_m";
    inline constexpr const char* gainH      = "gain_h";
    inline constexpr const char* bypUpwdL   = "byp_upwd_l";
    inline constexpr const char* bypUpwdM   = "byp_upwd_m";
    inline constexpr const char* bypUpwdH   = "byp_upwd_h";
    inline constexpr const char* bypDnwdL   = "byp_dnwd_l";
    inline constexpr const char* bypDnwdM   = "byp_dnwd_m";
    inline constexpr const char* bypDnwdH   = "byp_dnwd_h";
    inline constexpr const char* upwdStrgth = "upwd_strgth";
    inline constexpr const char* dnwdStrgth = "dnwd_strgth";
    inline constexpr const char* bypass     = "bypass";
}

struct ParamInfo
{
    int index;
    const char* id;
    const char* name;
    float defaultValue;
    const char* label;
    bool isBool;
};

inline const std::array<ParamInfo, kNumParams>& getParamTable()
{
    static const std::array<ParamInfo, kNumParams> table {{
        { kDepth,      ParamIDs::depth,      "Depth",       1.0f, "%",  false },
        { kTime,       ParamIDs::time,       "Time",        0.5f, "%",  false },
        { kInGain,     ParamIDs::inGain,     "In Gain",     0.5f, "dB", false },
        { kOutGain,    ParamIDs::outGain,    "Out Gain",    0.5f, "dB", false },
        { kCleanXov,   ParamIDs::cleanXov,   "Clean XOV",   0.0f, "",   true  },
        { kThreshL,    ParamIDs::threshL,    "Thresh L",    0.5f, "%",  false },
        { kThreshM,    ParamIDs::threshM,    "Thresh M",    0.5f, "%",  false },
        { kThreshH,    ParamIDs::threshH,    "Thresh H",    0.5f, "%",  false },
        { kGainL,      ParamIDs::gainL,      "Gain L",      0.5f, "dB", false },
        { kGainM,      ParamIDs::gainM,      "Gain M",      0.5f, "dB", false },
        { kGainH,      ParamIDs::gainH,      "Gain H",      0.5f, "dB", false },
        { kBypUpwdL,   ParamIDs::bypUpwdL,   "Byp Upwd L",  0.0f, "",   true  },
        { kBypUpwdM,   ParamIDs::bypUpwdM,   "Byp Upwd M",  0.0f, "",   true  },
        { kBypUpwdH,   ParamIDs::bypUpwdH,   "Byp Upwd H",  0.0f, "",   true  },
        { kBypDnwdL,   ParamIDs::bypDnwdL,   "Byp Dnwd L",  0.0f, "",   true  },
        { kBypDnwdM,   ParamIDs::bypDnwdM,   "Byp Dnwd M",  0.0f, "",   true  },
        { kBypDnwdH,   ParamIDs::bypDnwdH,   "Byp Dnwd H",  0.0f, "",   true  },
        { kUpwdStrgth, ParamIDs::upwdStrgth, "Upwd Strgth", 0.5f, "%",  false },
        { kDnwdStrgth, ParamIDs::dnwdStrgth, "Dnwd Strgth", 0.5f, "%",  false },
        { kBypass,     ParamIDs::bypass,     "Bypass",      0.0f, "",   true  }
    }};
    return table;
}

inline float timeNormToMultiplier (float v)
{
    return (v > 0.5f) ? ((v - 0.5f) * 18.0f + 1.0f) : (v * 2.0f);
}

inline float multiplierToTimeNorm (float m)
{
    if (m <= 1.0f)
        return juce::jlimit (0.0f, 1.0f, m * 0.5f);
    return juce::jlimit (0.0f, 1.0f, (m - 1.0f) / 18.0f + 0.5f);
}

inline float ioGainNormToLinear (float v)
{
    return (v > 0.5f) ? ((v - 0.5f) * 16.0f + 1.0f) : (v * 2.0f);
}

inline float linearToIoGainNorm (float g)
{
    if (g <= 1.0f)
        return juce::jlimit (0.0f, 1.0f, g * 0.5f);
    return juce::jlimit (0.0f, 1.0f, (g - 1.0f) / 16.0f + 0.5f);
}

inline juce::String formatParameterValue (int index, float v)
{
    char buf[32] {};
    switch (index)
    {
        case kDepth:
            std::snprintf (buf, sizeof (buf), "%d", static_cast<int> (v * 100.0f + 0.5f));
            return buf;

        case kTime:
        {
            const float m = timeNormToMultiplier (v);
            std::snprintf (buf, sizeof (buf), "%d", static_cast<int> (m * 100.0f + 0.5f));
            return buf;
        }

        case kInGain:
        case kOutGain:
        {
            if (v < 0.001f)
                return "-48";
            const double lin = ioGainNormToLinear (v);
            const double db = std::log (lin) * k20OverLn10;
            std::snprintf (buf, sizeof (buf), "%.01f", db);
            return buf;
        }

        case kCleanXov:
            return (v > 0.0f) ? "ON" : "OFF";

        case kThreshL:
        case kThreshM:
        case kThreshH:
        case kUpwdStrgth:
        case kDnwdStrgth:
            std::snprintf (buf, sizeof (buf), "%d", static_cast<int> (v * 200.0f + 0.5f));
            return buf;

        case kGainL:
        case kGainM:
        case kGainH:
        {
            const double lin = static_cast<double> (v) * 2.0;
            if (lin <= 1e-6)
                return "-inf";
            const double db = std::log (lin) * k20OverLn10;
            std::snprintf (buf, sizeof (buf), "%.01f", db);
            return buf;
        }

        case kBypUpwdL:
        case kBypUpwdM:
        case kBypUpwdH:
        case kBypDnwdL:
        case kBypDnwdM:
        case kBypDnwdH:
        case kBypass:
            return (v > 0.0f) ? "BYPASS" : "--";

        default:
            return {};
    }
}

inline juce::String formatParameterDisplayWithUnit (int index, float v)
{
    const auto& table = getParamTable();
    const juce::String valueStr = formatParameterValue (index, v);
    const char* unit = table[static_cast<size_t> (index)].label;
    if (unit != nullptr && unit[0] != '\0')
        return valueStr + " " + unit;
    return valueStr;
}

inline float parseParameterValue (int index, const juce::String& text)
{
    const auto trimmed = text.trim();
    const auto lower = trimmed.toLowerCase();

    if (index == kCleanXov || index == kBypass
        || (index >= kBypUpwdL && index <= kBypDnwdH))
    {
        if (lower == "on" || lower == "bypass" || lower == "true" || lower.getFloatValue() > 0.0f)
            return 1.0f;
        return 0.0f;
    }

    if (lower.contains ("-inf"))
        return 0.0f;

    const float numeric = trimmed.retainCharacters ("0123456789.-+").getFloatValue();

    switch (index)
    {
        case kDepth:
            return juce::jlimit (0.0f, 1.0f, numeric / 100.0f);

        case kTime:
            return multiplierToTimeNorm (numeric / 100.0f);

        case kInGain:
        case kOutGain:
        {
            if (numeric <= -48.0f)
                return 0.0f;
            const float lin = static_cast<float> (std::exp (static_cast<double> (numeric) * kLn10Over20));
            return linearToIoGainNorm (lin);
        }

        case kThreshL:
        case kThreshM:
        case kThreshH:
        case kUpwdStrgth:
        case kDnwdStrgth:
            return juce::jlimit (0.0f, 1.0f, numeric / 200.0f);

        case kGainL:
        case kGainM:
        case kGainH:
        {
            const float lin = static_cast<float> (std::exp (static_cast<double> (numeric) * kLn10Over20));
            return juce::jlimit (0.0f, 1.0f, lin * 0.5f);
        }

        default:
            return juce::jlimit (0.0f, 1.0f, numeric);
    }
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto& table = getParamTable();

    for (const auto& info : table)
    {
        if (info.isBool)
        {
            auto attrs = juce::AudioParameterBoolAttributes()
                .withLabel (info.label)
                .withStringFromValueFunction ([idx = info.index] (bool value, int)
                {
                    return formatParameterValue (idx, value ? 1.0f : 0.0f);
                })
                .withValueFromStringFunction ([idx = info.index] (const juce::String& s)
                {
                    return parseParameterValue (idx, s) > 0.5f;
                });

            layout.add (std::make_unique<juce::AudioParameterBool> (
                juce::ParameterID { info.id, 1 },
                info.name,
                info.defaultValue > 0.5f,
                attrs));
        }
        else
        {
            auto attrs = juce::AudioParameterFloatAttributes()
                .withLabel (info.label)
                .withStringFromValueFunction ([idx = info.index] (float value, int)
                {
                    return formatParameterValue (idx, value);
                })
                .withValueFromStringFunction ([idx = info.index] (const juce::String& s)
                {
                    return parseParameterValue (idx, s);
                });

            layout.add (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { info.id, 1 },
                info.name,
                juce::NormalisableRange<float> (0.0f, 1.0f, 0.0f),
                info.defaultValue,
                attrs));
        }
    }

    return layout;
}

} // namespace ott
