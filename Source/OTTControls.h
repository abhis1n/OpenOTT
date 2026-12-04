#pragma once

#include <JuceHeader.h>
#include "OTTParameters.h"
#include <cmath>
#include <functional>

namespace ott
{

inline float dbToMeterNorm (float db) noexcept
{
    if (db < -80.0f)
        return 0.0f;
    if (db > 0.0f)
        return 1.0f;
    return 1.0f - db * (-0.0125f); // (db + 80) / 80
}

inline double computeDnThreshDb (int band, float threshNorm) noexcept
{
    static constexpr double kOffsets[3] = { 33.8, 30.2, 35.5 };
    return (static_cast<double> (threshNorm) - 0.5) * 48.0 - kOffsets[band];
}

inline double computeUpThreshDb (int band, float threshNorm) noexcept
{
    static constexpr double kOffsets[3] = { 40.8, 41.8, 40.8 };
    return (static_cast<double> (threshNorm) - 0.5) * 48.0 - kOffsets[band];
}

inline juce::Font makeUIFont (const juce::Typeface::Ptr& typeface, float emHeightPx)
{
    // Scale TTF unitsPerEm (2048) to JUCE ascent+descent (1900 - (-500) = 2400) so em size matches VSTGUI/GDI
    constexpr float kEmToJuceHeight = 2400.0f / 2048.0f;
    if (typeface != nullptr)
        return juce::Font (juce::FontOptions (typeface).withHeight (emHeightPx * kEmToJuceHeight));

    return juce::Font (juce::FontOptions (emHeightPx * kEmToJuceHeight, juce::Font::bold));
}

/**
 * Shared rotary slider behavior for OTT knobs (Ctrl+left-click resets to default).
 */
class OTTBaseKnob : public juce::Slider
{
public:
    explicit OTTBaseKnob (int parameterIndex, int dragSensitivity)
        : paramIndex (parameterIndex)
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setMouseDragSensitivity (dragSensitivity);
        setRange (0.0, 1.0, 0.0);

        const auto& table = getParamTable();
        setDoubleClickReturnValue (true, table[static_cast<size_t> (paramIndex)].defaultValue);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isLeftButtonDown() && e.mods.isCtrlDown() && ! e.mods.isAltDown() && ! e.mods.isShiftDown())
        {
            suppressDragAfterReset = true;
            const auto& table = getParamTable();
            setValue (table[static_cast<size_t> (paramIndex)].defaultValue, juce::sendNotificationSync);
            return;
        }

        suppressDragAfterReset = false;
        juce::Slider::mouseDown (e);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! suppressDragAfterReset)
            juce::Slider::mouseDrag (e);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (suppressDragAfterReset)
        {
            suppressDragAfterReset = false;
            return;
        }
        juce::Slider::mouseUp (e);
    }

protected:
    int paramIndex = 0;

private:
    bool suppressDragAfterReset = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OTTBaseKnob)
};

/**
 * Main rotary knob matching CCustomOTTMainKnob (knob_base.png + 3-pass antialiased pointer notch).
 */
class OTTMainKnob : public OTTBaseKnob
{
public:
    OTTMainKnob (int parameterIndex, juce::Image baseSprite)
        : OTTBaseKnob (parameterIndex, 200), knobBase (std::move (baseSprite))
    {
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        if (knobBase.isValid())
        {
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (knobBase, bounds);
        }

        const float scale = bounds.getWidth() / 80.0f;
        const float cx = bounds.getWidth() * 0.5f;
        const float cy = 39.5f * scale;

        const double norm = valueToProportionOfLength (getValue());
        const double angleRad = (norm - 0.5) * 270.0 * (juce::MathConstants<double>::pi / 180.0);
        const float dx = static_cast<float> (std::sin (angleRad));
        const float dy = static_cast<float> (-std::cos (angleRad));

        const float outerRx = (24.0f - 3.5f) * scale;
        const float outerRy = (24.5f - 3.5f) * scale;
        const float innerRx = outerRx * 0.45454545f + 1.0f;
        const float innerRy = outerRy * 0.45454545f + 1.0f;

        const float x1 = cx + dx * innerRx;
        const float y1 = cy + dy * innerRy;
        const float x2 = cx + dx * outerRx;
        const float y2 = cy + dy * outerRy;

        const float shadowY1 = 3.0f * scale;
        const float shadowY2 = 1.5f * scale;
        const float thickShadow = 5.0f * scale;
        const float thickMain = 4.0f * scale;

        auto drawNotch = [&] (float yOff, float thickness, juce::Colour colour)
        {
            juce::Path p;
            p.startNewSubPath (x1, y1 + yOff);
            p.lineTo (x2, y2 + yOff);
            g.setColour (colour);
            g.strokePath (p, juce::PathStrokeType (thickness, juce::PathStrokeType::mitered,
                                                    juce::PathStrokeType::butt));
        };

        drawNotch (shadowY1, thickShadow, juce::Colour (0x2c0f1010));
        drawNotch (shadowY2, thickShadow, juce::Colour (0xbc0f1010));
        drawNotch (0.0f,     thickMain,   juce::Colour (0xffe6e7e9));
    }

private:
    juce::Image knobBase;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OTTMainKnob)
};

/**
 * Screen band gain knob matching CCustomOTTScreenKnob (knob_ring.png + cyan/mint wedge arc).
 */
class OTTScreenKnob : public OTTBaseKnob
{
public:
    OTTScreenKnob (int parameterIndex, juce::Image ringSprite)
        : OTTBaseKnob (parameterIndex, 180), knobRing (std::move (ringSprite))
    {
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        if (knobRing.isValid())
        {
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (knobRing, bounds);
        }

        const float scale = bounds.getWidth() / 80.0f;
        const float cx = bounds.getWidth() * 0.5f;
        const float cy = bounds.getHeight() * 0.5f;
        const float arcRadius = (bounds.getWidth() * 0.275f) - 1.0f * scale;

        const float norm = static_cast<float> (valueToProportionOfLength (getValue()));
        constexpr float kDegToRad = juce::MathConstants<float>::pi / 180.0f;
        const float angle1 = ((norm - 0.02f) - 0.5f) * 270.0f * kDegToRad;
        const float angle2 = ((norm + 0.02f) - 0.5f) * 270.0f * kDegToRad;
        const float midAngle = (norm - 0.5f) * 270.0f * kDegToRad;

        const float dx = std::sin (midAngle);
        const float dy = -std::cos (midAngle);
        const float px = -dy; // Clockwise perpendicular to (dx, dy)
        const float py = dx;

        const float pivotDist = arcRadius * 0.36363637f;
        const float pivotX = cx + dx * pivotDist;
        const float pivotY = cy + dy * pivotDist;
        const float halfBase = 2.0f * scale;

        // Major arc the long way around (fVar5 < fVar7 == false in CCustomOTTScreenKnob) + radial slot cutout
        juce::Path disk;
        disk.addCentredArc (cx, cy, arcRadius, arcRadius, 0.0f,
                            angle2, angle1 + juce::MathConstants<float>::twoPi, true);
        disk.lineTo (pivotX - px * halfBase, pivotY - py * halfBase);
        disk.lineTo (pivotX + px * halfBase, pivotY + py * halfBase);
        disk.closeSubPath();

        g.setColour (juce::Colour (0x8ad0ffeb));
        g.fillPath (disk);
    }

private:
    juce::Image knobRing;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OTTScreenKnob)
};

/**
 * Inline editable knob value readout matching OTT's CTextEdit boxes.
 */
class OTTValueReadout : public juce::Label
{
public:
    OTTValueReadout (int parameterIndex, juce::AudioProcessorValueTreeState& state, juce::Typeface::Ptr typeface)
        : paramIndex (parameterIndex), apvts (state), fontTypeface (std::move (typeface))
    {
        setBorderSize (juce::BorderSize<int> (0));
        setJustificationType (juce::Justification::centred);
        setMinimumHorizontalScale (1.0f);
        setEditable (true, true, false);
        setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId, juce::Colour (0xffc9d9e4));
        setColour (juce::Label::backgroundWhenEditingColourId, juce::Colour (0xe0161c22));
        setColour (juce::Label::textWhenEditingColourId, juce::Colour (0xffc9d9e4));
        setColour (juce::Label::outlineWhenEditingColourId, juce::Colour (0xff30bdff));

        onTextChange = [this]
        {
            const auto& table = getParamTable();
            if (auto* param = apvts.getParameter (table[static_cast<size_t> (paramIndex)].id))
            {
                const float parsed = parseParameterValue (paramIndex, getText());
                param->beginChangeGesture();
                param->setValueNotifyingHost (parsed);
                param->endChangeGesture();
            }
            syncFromParameter();
        };

        syncFromParameter();
    }

    void setFontEmHeight (float emHeightPx)
    {
        currentEmHeightPx = emHeightPx;
        setFont (makeUIFont (fontTypeface, currentEmHeightPx));
    }

    void resized() override
    {
        setFont (makeUIFont (fontTypeface, currentEmHeightPx));
    }

    void syncFromParameter()
    {
        if (isBeingEdited())
            return;

        const auto& table = getParamTable();
        if (const auto* raw = apvts.getRawParameterValue (table[static_cast<size_t> (paramIndex)].id))
        {
            const juce::String formatted = formatParameterDisplayWithUnit (paramIndex, raw->load (std::memory_order_relaxed));
            if (getText() != formatted)
                setText (formatted, juce::dontSendNotification);
        }
    }

private:
    int paramIndex;
    juce::AudioProcessorValueTreeState& apvts;
    juce::Typeface::Ptr fontTypeface;
    float currentEmHeightPx = 24.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OTTValueReadout)
};

/**
 * 3-zone band threshold & RMS/GR bar meter matching MyVUMeter in OTT.vst3.
 * Drag horizontally to adjust band threshold; Ctrl+left-click on the
 * left/right zones to enable or disable Upward/Downward compression for this band.
 */
class OTTVUMeter : public juce::Component
{
public:
    OTTVUMeter (int bandIdx, juce::AudioProcessorValueTreeState& state)
        : band (bandIdx), apvts (state)
    {
        static constexpr int kThreshIds[3]  = { kThreshL, kThreshM, kThreshH };
        static constexpr int kBypUpIds[3]   = { kBypUpwdL, kBypUpwdM, kBypUpwdH };
        static constexpr int kBypDnIds[3]   = { kBypDnwdL, kBypDnwdM, kBypDnwdH };

        const auto& table = getParamTable();
        threshParamId = table[static_cast<size_t> (kThreshIds[band])].id;
        bypUpParamId  = table[static_cast<size_t> (kBypUpIds[band])].id;
        bypDnParamId  = table[static_cast<size_t> (kBypDnIds[band])].id;
    }

    void updateMetrics (float meterRmsLin, float gainReductionLin)
    {
        const float clampedRms = std::max (meterRmsLin, 1.0e-12f);
        const float clampedGr  = std::max (gainReductionLin, 1.0e-12f);

        currentRmsDb = static_cast<float> (std::log (static_cast<double> (clampedRms)) * k20OverLn10);
        currentGrDb  = static_cast<float> (std::log (static_cast<double> (clampedGr)) * k20OverLn10);

        threshNorm = apvts.getRawParameterValue (threshParamId)->load (std::memory_order_relaxed);
        bypUpwd = apvts.getRawParameterValue (bypUpParamId)->load (std::memory_order_relaxed) > 0.5f;
        bypDnwd = apvts.getRawParameterValue (bypDnParamId)->load (std::memory_order_relaxed) > 0.5f;

        repaint();
    }

    float getCurrentGrDb() const noexcept { return currentGrDb; }

    void paint (juce::Graphics& g) override
    {
        const float w = static_cast<float> (getWidth());
        const float h = static_cast<float> (getHeight());
        if (w <= 0.0f || h <= 0.0f)
            return;

        const float upNorm = dbToMeterNorm (static_cast<float> (computeUpThreshDb (band, threshNorm)));
        const float dnNorm = dbToMeterNorm (static_cast<float> (computeDnThreshDb (band, threshNorm)));
        const float upPos  = upNorm * w;
        const float dnPos  = dnNorm * w;

        const float inRmsNorm  = dbToMeterNorm (currentRmsDb);
        const float outRmsNorm = dbToMeterNorm (currentRmsDb + currentGrDb);

        // 1. Center deadband slot only (between upPos and dnPos, matching MyVUMeter::draw)
        const float deadLeft = std::min (upPos, dnPos);
        const float deadWidth = std::abs (dnPos - upPos);
        if (deadWidth > 0.0f)
        {
            g.setColour (juce::Colour (0x4c000000));
            g.fillRect (deadLeft, 0.0f, deadWidth, h);
        }

        // 2. Downward threshold zone (right half)
        g.setColour (juce::Colour (bypDnwd ? 0x10ffffff : 0x9953a05c));
        g.fillRect (dnPos, 0.0f, std::max (0.0f, w - dnPos), h);

        // 3. Upward threshold zone (left half)
        g.setColour (juce::Colour (bypUpwd ? 0x10ffffff : 0x99a9927b));
        g.fillRect (0.0f, 0.0f, std::max (0.0f, upPos), h);

        // 4. Post-compression RMS thin yellow output bar (h * 0.45 .. h * 0.55)
        const float barY = h * 0.45f;
        const float barH = std::max (1.0f, h - 2.0f * barY);
        g.setColour (juce::Colour (0xffffde00));
        g.fillRect (0.0f, barY, outRmsNorm * w, barH);

        // 5. Input RMS tall white vertical marker (h * 0.20 .. h * 0.80)
        const float scale = w / 368.0f;
        const float needleHalfW = std::max (1.0f, std::round (scale * 3.0f));
        const float needleCenterX = inRmsNorm * w;
        const float needleY = h * 0.2f;
        const float needleH = h - 2.0f * needleY;
        g.setColour (juce::Colour (0xffffffff));
        g.fillRect (needleCenterX - needleHalfW, needleY, needleHalfW * 2.0f, needleH);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const float w = static_cast<float> (getWidth());
        if (w <= 0.0f || ! e.mods.isLeftButtonDown())
            return;

        const float upPos = dbToMeterNorm (static_cast<float> (computeUpThreshDb (band, threshNorm))) * w;
        const float dnPos = dbToMeterNorm (static_cast<float> (computeDnThreshDb (band, threshNorm))) * w;

        if (e.mods.isCtrlDown() && ! e.mods.isAltDown() && ! e.mods.isShiftDown())
        {
            if (e.position.x >= 0.0f && e.position.x < upPos)
                toggleBoolParam (bypUpParamId);

            const float dnMin = std::min (dnPos, w);
            const float dnMax = std::max (dnPos, w);
            if (e.position.x >= dnMin && e.position.x < dnMax)
                toggleBoolParam (bypDnParamId);
            return;
        }

        isDraggingThresh = true;
        dragStartThresh = threshNorm;
        dragStartNormX = e.position.x / w;
        if (auto* param = apvts.getParameter (threshParamId))
            param->beginChangeGesture();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! isDraggingThresh)
            return;

        const float w = static_cast<float> (getWidth());
        if (w <= 0.0f)
            return;

        const float nextVal = juce::jlimit (0.0f, 1.0f, dragStartThresh + (e.position.x / w - dragStartNormX));
        if (auto* param = apvts.getParameter (threshParamId))
            param->setValueNotifyingHost (nextVal);

        threshNorm = nextVal;
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (isDraggingThresh)
        {
            isDraggingThresh = false;
            if (auto* param = apvts.getParameter (threshParamId))
                param->endChangeGesture();
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.mods.isAltDown() || e.mods.isPopupMenu())
            return;

        if (auto* param = apvts.getParameter (threshParamId))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (0.5f);
            param->endChangeGesture();
        }
        threshNorm = 0.5f;
        repaint();
    }

private:
    void toggleBoolParam (const char* paramId)
    {
        if (auto* param = apvts.getParameter (paramId))
        {
            const bool cur = param->getValue() > 0.5f;
            param->beginChangeGesture();
            param->setValueNotifyingHost (cur ? 0.0f : 1.0f);
            param->endChangeGesture();
        }
    }

    int band = 0;
    juce::AudioProcessorValueTreeState& apvts;
    const char* threshParamId = nullptr;
    const char* bypUpParamId  = nullptr;
    const char* bypDnParamId  = nullptr;

    float currentRmsDb = -120.0f;
    float currentGrDb  = 0.0f;
    float threshNorm   = 0.5f;
    bool  bypUpwd      = false;
    bool  bypDnwd      = false;

    bool  isDraggingThresh = false;
    float dragStartThresh  = 0.5f;
    float dragStartNormX   = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OTTVUMeter)
};

/**
 * Corner drag handle matching OTT.vst3 bottom-right ResizeControl.
 */
class OTTResizeHandle : public juce::Component
{
public:
    OTTResizeHandle()
    {
        setMouseCursor (juce::MouseCursor::BottomRightCornerResizeCursor);
    }

    std::function<void (juce::Point<int>)> onDragStart;
    std::function<void (juce::Point<int>)> onDragMove;
    std::function<void ()>                 onDragEnd;

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isLeftButtonDown() && onDragStart)
            onDragStart (e.getScreenPosition());
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mods.isLeftButtonDown() && onDragMove)
            onDragMove (e.getScreenPosition());
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (onDragEnd)
            onDragEnd();
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OTTResizeHandle)
};

} // namespace ott
