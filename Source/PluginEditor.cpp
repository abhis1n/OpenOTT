#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "PrefsManager.h"
#include <array>
#include <cstdio>

#if JUCE_WINDOWS
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef NOGDI
  #define NOGDI
 #endif
 #include <windows.h>
#endif

namespace
{

constexpr int kBaseWidth  = 620;
constexpr int kBaseHeight = 880;
constexpr float kMinScale = 0.5f;
constexpr float kMaxScale = 2.0f;

constexpr std::array<int, 6> kMainKnobParamIds {{
    ott::kDepth, ott::kTime, ott::kInGain, ott::kOutGain, ott::kUpwdStrgth, ott::kDnwdStrgth
}};

constexpr std::array<int, 3> kBandGainParamIds {{
    ott::kGainL, ott::kGainM, ott::kGainH
}};

struct LogicalRect
{
    int x;
    int y;
    int w;
    int h;

    juce::Rectangle<int> scaled (float s) const noexcept
    {
        return {
            juce::roundToInt (static_cast<float> (x) * s),
            juce::roundToInt (static_cast<float> (y) * s),
            juce::roundToInt (static_cast<float> (w) * s),
            juce::roundToInt (static_cast<float> (h) * s)
        };
    }
};

constexpr LogicalRect kZoomCornerRect { 0, 0, 64, 64 };
constexpr LogicalRect kResizeCornerRect { 552, 812, 64, 64 };
constexpr LogicalRect kBannerRect { 50, 92, 405, 32 };
constexpr LogicalRect kXferLogoRect { 446, 38, 132, 87 };

constexpr std::array<LogicalRect, 6> kMainKnobRects {{
    { 60,  180, 80, 102 },
    { 200, 180, 80, 102 },
    { 340, 180, 80, 102 },
    { 480, 180, 80, 102 },
    { 180, 700, 80, 102 },
    { 340, 700, 80, 102 }
}};

constexpr std::array<LogicalRect, 6> kMainReadoutRects {{
    { 50,  298, 100, 30 },
    { 190, 298, 100, 30 },
    { 330, 298, 100, 30 },
    { 470, 298, 100, 30 },
    { 170, 818, 100, 30 },
    { 330, 818, 100, 30 }
}};

// Order: 0 = Low (bottom row), 1 = Mid (middle row), 2 = High (top row)
constexpr std::array<LogicalRect, 3> kBandMeterRects {{
    { 108, 588, 368, 52 },
    { 108, 492, 368, 52 },
    { 108, 396, 368, 52 }
}};

constexpr std::array<LogicalRect, 3> kBandDeltaRects {{
    { 12, 588, 72, 52 },
    { 12, 492, 72, 52 },
    { 12, 396, 72, 52 }
}};

constexpr std::array<LogicalRect, 3> kBandGainKnobRects {{
    { 494, 574, 80, 80 },
    { 494, 478, 80, 80 },
    { 494, 382, 80, 80 }
}};

#if JUCE_WINDOWS
template <typename PopulateFn, typename HandleFn>
void showNativePopupMenu (juce::Component& owner,
                          std::function<juce::Point<int> (HWND)> getScreenOrigin,
                          UINT flags,
                          PopulateFn&& populateMenu,
                          HandleFn&& onCommand)
{
    auto safeOwner = juce::Component::SafePointer<juce::Component> (&owner);
    juce::MessageManager::callAsync ([safeOwner,
                                      getScreenOrigin = std::move (getScreenOrigin),
                                      flags,
                                      populate = std::forward<PopulateFn> (populateMenu),
                                      handle = std::forward<HandleFn> (onCommand)]
    {
        if (safeOwner == nullptr)
            return;

        if (auto* peer = safeOwner->getPeer())
        {
            if (auto hwnd = static_cast<HWND> (peer->getNativeHandle()))
            {
                if (HMENU hMenu = CreatePopupMenu())
                {
                    populate (hMenu);
                    const auto origin = getScreenOrigin (hwnd);
                    const UINT cmd = static_cast<UINT> (TrackPopupMenu (
                        hMenu,
                        TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN | flags,
                        origin.x, origin.y, 0, hwnd, nullptr));
                    DestroyMenu (hMenu);

                    if (safeOwner != nullptr && cmd != 0)
                        handle (cmd);
                }
            }
        }
    });
}
#endif

} // namespace

//==============================================================================
OpenOTTAudioProcessorEditor::OpenOTTAudioProcessorEditor (OpenOTTAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    bgImage = juce::ImageCache::getFromMemory (BinaryData::background_png, BinaryData::background_pngSize);
    knobBaseImage = juce::ImageCache::getFromMemory (BinaryData::knob_base_png, BinaryData::knob_base_pngSize);
    knobRingImage = juce::ImageCache::getFromMemory (BinaryData::knob_ring_png, BinaryData::knob_ring_pngSize);
    robotoTypeface = juce::Typeface::createSystemTypefaceFor (BinaryData::RobotoCondensedBold_ttf,
                                                              BinaryData::RobotoCondensedBold_ttfSize);

    auto& apvts = audioProcessor.getAPVTS();
    const auto& paramTable = ott::getParamTable();

    for (size_t i = 0; i < 6; ++i)
    {
        const int pIdx = kMainKnobParamIds[i];
        mainKnobs[i] = std::make_unique<ott::OTTMainKnob> (pIdx, knobBaseImage);
        addAndMakeVisible (*mainKnobs[i]);
        mainKnobAttachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            apvts, paramTable[static_cast<size_t> (pIdx)].id, *mainKnobs[i]);

        mainValueReadouts[i] = std::make_unique<ott::OTTValueReadout> (pIdx, apvts, robotoTypeface);
        addAndMakeVisible (*mainValueReadouts[i]);
    }

    for (size_t b = 0; b < 3; ++b)
    {
        const int gIdx = kBandGainParamIds[b];
        bandGainKnobs[b] = std::make_unique<ott::OTTScreenKnob> (gIdx, knobRingImage);
        addAndMakeVisible (*bandGainKnobs[b]);
        bandGainAttachments[b] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            apvts, paramTable[static_cast<size_t> (gIdx)].id, *bandGainKnobs[b]);

        bandMeters[b] = std::make_unique<ott::OTTVUMeter> (static_cast<int> (b), apvts);
        addAndMakeVisible (*bandMeters[b]);

        bandGainDeltaLabels[b] = std::make_unique<juce::Label>();
        bandGainDeltaLabels[b]->setBorderSize (juce::BorderSize<int> (0));
        bandGainDeltaLabels[b]->setJustificationType (juce::Justification::centred);
        bandGainDeltaLabels[b]->setMinimumHorizontalScale (1.0f);
        bandGainDeltaLabels[b]->setColour (juce::Label::textColourId, juce::Colour (0xffc9e4e3));
        bandGainDeltaLabels[b]->setText ("0.0", juce::dontSendNotification);
        bandGainDeltaLabels[b]->setInterceptsMouseClicks (false, false);
        addAndMakeVisible (*bandGainDeltaLabels[b]);
    }

    bannerLabel.setBorderSize (juce::BorderSize<int> (0));
    bannerLabel.setJustificationType (juce::Justification::centredLeft);
    bannerLabel.setMinimumHorizontalScale (1.0f);
    bannerLabel.setColour (juce::Label::textColourId, juce::Colour (0xff22272b));
    bannerLabel.setText ("MULTIBAND UP/DOWN COMPRESSOR", juce::dontSendNotification);
    bannerLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (bannerLabel);

    resizeHandle.onDragStart = [this] (juce::Point<int> screenPos)
    {
        resizeDragStartScreen = screenPos;
        resizeDragStartWidth = getWidth();
        isResizingOverlayActive = true;
        updateScaleOverlayText();
        repaint();
    };

    resizeHandle.onDragMove = [this] (juce::Point<int> screenPos)
    {
        const int dx = screenPos.x - resizeDragStartScreen.x;
        const int dy = screenPos.y - resizeDragStartScreen.y;
        const float aspect = static_cast<float> (kBaseWidth) / static_cast<float> (kBaseHeight);
        const float scaledDy = static_cast<float> (dy) * aspect;
        const float rawDelta = (std::abs (static_cast<float> (dx)) >= std::abs (scaledDy))
                             ? static_cast<float> (dx)
                             : scaledDy;
        const float proposedWidth = static_cast<float> (resizeDragStartWidth) + rawDelta;
        setUIScale (proposedWidth / static_cast<float> (kBaseWidth), false);
        updateScaleOverlayText();
        repaint();
    };

    resizeHandle.onDragEnd = [this]
    {
        isResizingOverlayActive = false;
        ott::PrefsManager::saveDefaultZoom (uiScale);
        repaint();
    };

    addAndMakeVisible (resizeHandle);

    setResizable (false, false);
    setUIScale (ott::PrefsManager::loadDefaultZoom (1.0f), false);
    timerCallback();
    startTimer (33);
}

OpenOTTAudioProcessorEditor::~OpenOTTAudioProcessorEditor()
{
    stopTimer();
}

//==============================================================================
void OpenOTTAudioProcessorEditor::setUIScale (float newScale, bool persistPref)
{
    uiScale = juce::jlimit (kMinScale, kMaxScale, newScale);
    const int targetW = juce::roundToInt (static_cast<float> (kBaseWidth) * uiScale);
    const int targetH = juce::roundToInt (static_cast<float> (kBaseHeight) * uiScale);
    setSize (targetW, targetH);

    if (persistPref)
        ott::PrefsManager::saveDefaultZoom (uiScale);
}

void OpenOTTAudioProcessorEditor::updateScaleOverlayText()
{
    char buf[64] {};
    std::snprintf (buf, sizeof (buf), "Scale to: %.1f%% (%ix%i)",
                   static_cast<double> (uiScale * 100.0f), getWidth(), getHeight());
    resizeOverlayText = buf;
}

void OpenOTTAudioProcessorEditor::paint (juce::Graphics& g)
{
    if (bgImage.isValid())
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (bgImage, getLocalBounds().toFloat());
    }
    else
    {
        g.fillAll (juce::Colour (0xff20262c));
    }
}

void OpenOTTAudioProcessorEditor::paintOverChildren (juce::Graphics& g)
{
    if (! isResizingOverlayActive)
        return;

    if (bgImage.isValid())
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (bgImage, getLocalBounds().toFloat());
    }

    const float boxW = std::min (260.0f, static_cast<float> (getWidth()) - 16.0f);
    const float boxH = 44.0f;
    const auto box = getLocalBounds().toFloat().withSizeKeepingCentre (boxW, boxH).toNearestInt();

    g.setColour (juce::Colour (0xff7f7f7f));
    g.fillRect (box);

    // VSTGUI kNormalFontBig/kNormalFont use "Arial" at 18/12 UnitPixel (Arial winAscent+winDescent = 2288/2048 of em)
    const float scaleFontEm = (uiScale > 0.5f) ? 18.0f : 12.0f;
    g.setFont (juce::Font (juce::FontOptions ("Arial", scaleFontEm * (2288.0f / 2048.0f), juce::Font::plain)));

    g.setColour (juce::Colour (0xff000000));
    g.drawText (resizeOverlayText, box.translated (0, 2), juce::Justification::centred, false);

    g.setColour (juce::Colour (0xff30bdff));
    g.drawText (resizeOverlayText, box.translated (-2, 0), juce::Justification::centred, false);
}

void OpenOTTAudioProcessorEditor::resized()
{
    if (getWidth() > 0)
        uiScale = juce::jlimit (kMinScale, kMaxScale, static_cast<float> (getWidth()) / static_cast<float> (kBaseWidth));

    const float s = uiScale;
    const float uiFontEm = 24.0f * s;
    const auto uiFont = ott::makeUIFont (robotoTypeface, uiFontEm);

    for (size_t i = 0; i < 6; ++i)
    {
        mainKnobs[i]->setBounds (kMainKnobRects[i].scaled (s));
        mainValueReadouts[i]->setBounds (kMainReadoutRects[i].scaled (s));
        mainValueReadouts[i]->setFontEmHeight (uiFontEm);
    }

    for (size_t b = 0; b < 3; ++b)
    {
        bandMeters[b]->setBounds (kBandMeterRects[b].scaled (s));
        bandGainDeltaLabels[b]->setBounds (kBandDeltaRects[b].scaled (s));
        bandGainDeltaLabels[b]->setFont (uiFont);
        bandGainKnobs[b]->setBounds (kBandGainKnobRects[b].scaled (s));
    }

    bannerLabel.setBounds (kBannerRect.scaled (s));
    bannerLabel.setFont (uiFont);

    resizeHandle.setBounds (kResizeCornerRect.scaled (s));
}

void OpenOTTAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    const float s = uiScale;
    const auto pt = e.getPosition();

    if (e.mods.isLeftButtonDown() && kZoomCornerRect.scaled (s).contains (pt))
    {
        showZoomMenu();
        return;
    }

    if (e.mods.isPopupMenu())
    {
        showOptionsMenu();
        return;
    }

    if (kBannerRect.scaled (s).contains (pt))
    {
        if (e.mods.isShiftDown())
        {
            setUIScale (0.5f, true);
            return;
        }

        bannerShowUrl = ! bannerShowUrl;
        bannerResetTicks = 45;
        bannerLabel.setText (bannerShowUrl ? "WWW.XFERRECORDS.COM" : "VERSION 1.37", juce::dontSendNotification);
        return;
    }

    if (kXferLogoRect.scaled (s).contains (pt))
    {
        juce::URL ("https://www.xferrecords.com/").launchInDefaultBrowser();
        return;
    }
}

void OpenOTTAudioProcessorEditor::mouseMove (const juce::MouseEvent& e)
{
    const float s = uiScale;
    const auto pt = e.getPosition();
    const bool overClickable = kZoomCornerRect.scaled (s).contains (pt)
                            || kXferLogoRect.scaled (s).contains (pt)
                            || kBannerRect.scaled (s).contains (pt);
    setMouseCursor (overClickable ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void OpenOTTAudioProcessorEditor::showZoomMenu()
{
    static constexpr float kScales[] = { 0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 1.75f, 2.0f };
    static constexpr const wchar_t* kWideLabels[] = { L"50%", L"75%", L"100%", L"125%", L"150%", L"175%", L"200%" };
    static constexpr const char* kLabels[] = { "50%", "75%", "100%", "125%", "150%", "175%", "200%" };

    auto safeThis = juce::Component::SafePointer<OpenOTTAudioProcessorEditor> (this);

#if JUCE_WINDOWS
    showNativePopupMenu (*this,
        [] (HWND hwnd) -> juce::Point<int>
        {
            POINT pt { 0, 0 };
            ClientToScreen (hwnd, &pt);
            return { pt.x, pt.y };
        },
        TPM_LEFTBUTTON,
        [] (HMENU hMenu)
        {
            for (int i = 0; i < 7; ++i)
                AppendMenuW (hMenu, MF_STRING, static_cast<UINT_PTR> (i + 1), kWideLabels[i]);
        },
        [safeThis] (UINT cmd)
        {
            if (safeThis != nullptr && cmd >= 1 && cmd <= 7)
                safeThis->setUIScale (kScales[cmd - 1], true);
        });
    (void) kLabels;
#else
    juce::PopupMenu menu;
    for (int i = 0; i < 7; ++i)
        menu.addItem (i + 1, kLabels[i]);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (
                            localAreaToGlobal (juce::Rectangle<int> (0, 0, 1, 1))),
        [safeThis] (int choice)
        {
            if (safeThis != nullptr && choice >= 1 && choice <= 7)
                safeThis->setUIScale (kScales[choice - 1], true);
        });
    (void) kWideLabels;
#endif
}

void OpenOTTAudioProcessorEditor::showOptionsMenu()
{
    auto& apvts = audioProcessor.getAPVTS();
    const bool cleanXovActive = apvts.getRawParameterValue (ott::ParamIDs::cleanXov)->load() > 0.5f;
    const bool bypassActive = apvts.getRawParameterValue (ott::ParamIDs::bypass)->load() > 0.5f;

    auto toggleOption = [] (OpenOTTAudioProcessorEditor& ed, int choice)
    {
        const char* paramId = (choice == 100) ? ott::ParamIDs::cleanXov : ott::ParamIDs::bypass;
        if (auto* param = ed.audioProcessor.getAPVTS().getParameter (paramId))
        {
            const bool cur = param->getValue() > 0.5f;
            param->beginChangeGesture();
            param->setValueNotifyingHost (cur ? 0.0f : 1.0f);
            param->endChangeGesture();
        }
    };

    auto safeThis = juce::Component::SafePointer<OpenOTTAudioProcessorEditor> (this);

#if JUCE_WINDOWS
    showNativePopupMenu (*this,
        [] (HWND) -> juce::Point<int>
        {
            POINT cursorPt {};
            GetCursorPos (&cursorPt);
            return { cursorPt.x, cursorPt.y };
        },
        TPM_RIGHTBUTTON,
        [cleanXovActive, bypassActive] (HMENU hMenu)
        {
            AppendMenuW (hMenu, MF_STRING | (cleanXovActive ? MF_CHECKED : MF_UNCHECKED), 100, L"Clean XOV (LR4 Crossover)");
            AppendMenuW (hMenu, MF_STRING | (bypassActive ? MF_CHECKED : MF_UNCHECKED), 101, L"Bypass");
        },
        [safeThis, toggleOption] (UINT cmd)
        {
            if (safeThis != nullptr && (cmd == 100 || cmd == 101))
                toggleOption (*safeThis, static_cast<int> (cmd));
        });
#else
    juce::PopupMenu menu;
    menu.addItem (100, "Clean XOV (LR4 Crossover)", true, cleanXovActive);
    menu.addItem (101, "Bypass", true, bypassActive);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
        [safeThis, toggleOption] (int choice)
        {
            if (safeThis != nullptr && (choice == 100 || choice == 101))
                toggleOption (*safeThis, choice);
        });
#endif
}

void OpenOTTAudioProcessorEditor::timerCallback()
{
    for (auto& readout : mainValueReadouts)
        readout->syncFromParameter();

    char buf[24] {};
    for (int b = 0; b < 3; ++b)
    {
        const float rmsLin = audioProcessor.getBandMeterRmsLin (b);
        const float grLin  = audioProcessor.getBandGainReductionLin (b);
        bandMeters[static_cast<size_t> (b)]->updateMetrics (rmsLin, grLin);

        std::snprintf (buf, sizeof (buf), "%.01f", static_cast<double> (bandMeters[static_cast<size_t> (b)]->getCurrentGrDb()));
        bandGainDeltaLabels[static_cast<size_t> (b)]->setText (buf, juce::dontSendNotification);
    }

    if (bannerResetTicks > 0 && --bannerResetTicks == 0)
        bannerLabel.setText ("MULTIBAND UP/DOWN COMPRESSOR", juce::dontSendNotification);
}
