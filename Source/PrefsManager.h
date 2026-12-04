#pragma once

#include <JuceHeader.h>

namespace ott
{

/**
 * Persists UI zoom preference in OTTPrefs.json (%APPDATA%/OpenOTT/OTTPrefs.json),
 * matching XferPrefsManager schema ("Default Zoom", "b_Reserved", "s_Reserved").
 */
class PrefsManager
{
public:
    static juce::File getPrefsFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
            .getChildFile ("OpenOTT")
            .getChildFile ("OTTPrefs.json");
    }

    static float loadDefaultZoom (float fallbackScale = 1.0f)
    {
        const auto file = getPrefsFile();
        if (! file.existsAsFile())
            return fallbackScale;

        const auto parsed = juce::JSON::parse (file);
        if (auto* obj = parsed.getDynamicObject())
        {
            const auto zoomProp = obj->getProperty ("Default Zoom");
            if (zoomProp.isInt() || zoomProp.isInt64() || zoomProp.isDouble())
            {
                const float s = static_cast<float> (static_cast<double> (zoomProp) / 10000.0);
                if (s >= 0.5f && s <= 2.0f)
                    return s;
            }
        }
        return fallbackScale;
    }

    static void saveDefaultZoom (float scale)
    {
        const auto file = getPrefsFile();
        file.getParentDirectory().createDirectory();

        juce::DynamicObject::Ptr obj = new juce::DynamicObject();
        const int scaledInt = juce::roundToInt (juce::jlimit (0.5f, 2.0f, scale) * 10000.0f);

        obj->setProperty ("b_Reserved", false);
        obj->setProperty ("Default Zoom", scaledInt);
        obj->setProperty ("s_Reserved", juce::String());

        const juce::String jsonText = juce::JSON::toString (juce::var (obj.get()), false);
        file.replaceWithText (jsonText);
    }
};

} // namespace ott
