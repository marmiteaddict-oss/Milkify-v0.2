#include "PluginEditor.h"
#include "AboutWindow.h"

namespace
{
    constexpr float kPi = 3.14159265f;
    constexpr float kTwoPi = 6.2831853f;

    constexpr float groupDy    = -36.0f;  // the whole carton sits 36 px higher than its drawing coordinates
    constexpr float milkFloorY = 646.0f;  // milk surface at 0 %
    constexpr float milkRange  = 440.0f;  // how far it rises at 100 %
    constexpr float trackX = 60.0f, trackY = 715.0f, trackW = 360.0f, trackH = 40.0f;
    constexpr float knobMinX = 82.0f, knobMaxX = 398.0f, knobY = 735.0f;
    constexpr float gainCx = 240.0f, gainCy = 656.0f;

    juce::Font heavyFont (float size)
    {
        return juce::Font (juce::FontOptions ("Arial Black", size, juce::Font::plain));
    }

    // Adds points along an ellipse arc (angles in radians, y pointing down)
    void addArc (juce::Path& p, float cx, float cy, float rx, float ry, float a0, float a1, int steps = 72)
    {
        for (int i = 0; i <= steps; ++i)
        {
            const float a = a0 + (a1 - a0) * (float) i / (float) steps;
            p.lineTo (cx + rx * std::cos (a), cy + ry * std::sin (a));
        }
    }
}

MilkifyAudioProcessorEditor::MilkifyAudioProcessorEditor (MilkifyAudioProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p),
      levelAttachment   (*p.getMilkParameter(),    [this] (float v) { level  = v; repaint(); }),
      gainAttachment    (*p.getGainParameter(),    [this] (float v) { gainDb = v; repaint(); }),
      flavourAttachment (*p.getFlavourParameter(), [this] (float v) { flavour = juce::jlimit (0, 2, juce::roundToInt (v)); repaint(); })
{
    logoImage = juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
    dropImages[0] = juce::ImageCache::getFromMemory (BinaryData::drop_regular_png,    BinaryData::drop_regular_pngSize);
    dropImages[1] = juce::ImageCache::getFromMemory (BinaryData::drop_chocolate_png,  BinaryData::drop_chocolate_pngSize);
    dropImages[2] = juce::ImageCache::getFromMemory (BinaryData::drop_strawberry_png, BinaryData::drop_strawberry_pngSize);

    buildShapes();

    setSize (480, 900);
    setResizable (false, false);

    levelAttachment.sendInitialUpdate();
    gainAttachment.sendInitialUpdate();
    flavourAttachment.sendInitialUpdate();

    startTime = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

MilkifyAudioProcessorEditor::~MilkifyAudioProcessorEditor()
{
    aboutWindow.reset();
}

void MilkifyAudioProcessorEditor::buildShapes()
{
    // Glass body: straight sides, top and bottom edges both curved downward
    bodyPath.clear();
    bodyPath.startNewSubPath (110.0f, 200.0f);
    addArc (bodyPath, 240.0f, 200.0f, 130.0f, 24.0f, kPi, 0.0f);
    bodyPath.lineTo (370.0f, 622.0f);
    addArc (bodyPath, 240.0f, 622.0f, 130.0f, 24.0f, 0.0f, kPi);
    bodyPath.closeSubPath();

    // Inside of the glass, where the milk lives
    innerPath.clear();
    innerPath.startNewSubPath (113.0f, 203.0f);
    addArc (innerPath, 240.0f, 203.0f, 127.0f, 21.0f, kPi, 0.0f);
    innerPath.lineTo (367.0f, 622.0f);
    addArc (innerPath, 240.0f, 622.0f, 127.0f, 21.0f, 0.0f, kPi);
    innerPath.closeSubPath();

    // Gable roof
    roofPath.clear();
    roofPath.startNewSubPath (110.0f, 200.0f);
    roofPath.lineTo (150.0f, 112.0f);
    addArc (roofPath, 240.0f, 112.0f, 90.0f, 17.0f, kPi, 0.0f);
    roofPath.lineTo (370.0f, 200.0f);
    addArc (roofPath, 240.0f, 200.0f, 130.0f, 24.0f, 0.0f, kPi);
    roofPath.closeSubPath();

    neckPath.clear();
    neckPath.startNewSubPath (210.0f, 100.0f);
    neckPath.lineTo (210.0f, 126.0f);
    addArc (neckPath, 240.0f, 126.0f, 30.0f, 5.0f, kPi, 0.0f, 48);
    neckPath.lineTo (270.0f, 100.0f);
    neckPath.closeSubPath();

    capPath.clear();
    capPath.startNewSubPath (200.0f, 66.0f);
    addArc (capPath, 240.0f, 66.0f, 40.0f, 7.0f, kPi, 0.0f, 48);
    capPath.lineTo (280.0f, 100.0f);
    addArc (capPath, 240.0f, 100.0f, 40.0f, 7.0f, 0.0f, kPi, 48);
    capPath.closeSubPath();

    // Label band, curved like the rest of the horizontals
    bandPath.clear();
    bandPath.startNewSubPath (110.0f, 375.0f);
    addArc (bandPath, 240.0f, 375.0f, 130.0f, 24.0f, kPi, 0.0f);
    bandPath.lineTo (370.0f, 490.0f);
    addArc (bandPath, 240.0f, 490.0f, 130.0f, 24.0f, 0.0f, kPi);
    bandPath.closeSubPath();

    // The splash shape behind the logo
    swooshPath.clear();
    swooshPath.startNewSubPath (124.0f, 470.0f);
    swooshPath.quadraticTo (150.0f, 450.0f, 200.0f, 458.0f);
    swooshPath.quadraticTo (250.0f, 466.0f, 290.0f, 452.0f);
    swooshPath.quadraticTo (330.0f, 438.0f, 356.0f, 462.0f);
    swooshPath.lineTo (356.0f, 508.0f);
    swooshPath.quadraticTo (300.0f, 524.0f, 240.0f, 512.0f);
    swooshPath.quadraticTo (180.0f, 500.0f, 124.0f, 510.0f);
    swooshPath.closeSubPath();
}

const MilkifyAudioProcessorEditor::Palette& MilkifyAudioProcessorEditor::paletteFor (int f)
{
    static const Palette regular   { "Regular",    juce::Colour (0xffFBF8F0), juce::Colour (0xffE6E0D0), juce::Colour (0xff0B5BD3),
                                     juce::Colour (0xff1189F0), juce::Colour (0xff0B4FB8), juce::Colour (0xffFBF8F0), juce::Colour (0xff06368F) };
    static const Palette chocolate { "Chocolate",  juce::Colour (0xff8F5E3F), juce::Colour (0xff6B4128), juce::Colour (0xff5B3A29),
                                     juce::Colour (0xff7B4A2E), juce::Colour (0xff4B2A18), juce::Colour (0xff6B3E26), juce::Colour (0xffFFFFFF) };
    static const Palette strawb    { "Strawberry", juce::Colour (0xffF8B4C6), juce::Colour (0xffEE96AE), juce::Colour (0xffD6336C),
                                     juce::Colour (0xffE0457B), juce::Colour (0xffA5224F), juce::Colour (0xffF28CA6), juce::Colour (0xff4A0F26) };
    if (f == 1) return chocolate;
    if (f == 2) return strawb;
    return regular;
}

juce::Rectangle<float> MilkifyAudioProcessorEditor::buttonRect (int index)
{
    return { 60.0f + 124.0f * (float) index, 798.0f, 112.0f, 44.0f };
}

void MilkifyAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto& pal = paletteFor (flavour);
    const float p = juce::jlimit (0.0f, 1.0f, level / 100.0f);
    const float top = milkFloorY - p * milkRange;
    const float t = (float) ((juce::Time::getMillisecondCounterHiRes() - startTime) * 0.001);
    const auto outline = juce::Colour (0xff0A0F1A);
    const auto navy = juce::Colour (0xff0A1B33);

    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.fillAll (juce::Colour (0xffF3F7FB));

    // ---- The carton (everything inside this block is shifted up by 36 px) ----
    g.saveState();
    g.addTransform (juce::AffineTransform::translation (0.0f, groupDy));

    g.setColour (juce::Colours::black.withAlpha (0.16f));
    g.fillEllipse (82.0f, 644.0f, 316.0f, 20.0f);

    g.setColour (juce::Colour (0xffBCD4EC).withAlpha (0.6f));
    g.fillPath (bodyPath);

    // Milk: two lapping waves. Still at 0 %, livelier and sloshing up the sides as it rises.
    {
        g.saveState();
        g.reduceClipRegion (innerPath, {});

        auto surface = [&] (float x, float off, bool rev)
        {
            const float u  = (x - 240.0f) / 127.0f;
            const float s  = rev ? -1.0f : 1.0f;
            const float aw = 7.0f * p * (rev ? 0.8f : 1.0f);
            const float ac = (3.0f + 14.0f * p) * std::sqrt (p) * (0.7f + 0.3f * std::sin (kTwoPi * t / 4.0f));
            const float tl = 10.0f * p * std::sin (kTwoPi * t / 8.0f);
            return 21.0f * std::sqrt (std::max (0.0f, 1.0f - u * u)) + top + off
                 - aw * std::sin (kTwoPi * (x - 113.0f) / 120.0f - s * kTwoPi * t / 4.0f)
                 - ac * u * u - tl * u;
        };
        auto wave = [&] (float off, bool rev, juce::Colour c)
        {
            juce::Path w;
            w.startNewSubPath (113.0f, 700.0f);
            for (float x = 113.0f; x <= 367.0f; x += 2.0f)
                w.lineTo (x, surface (x, off, rev));
            w.lineTo (367.0f, 700.0f);
            w.closeSubPath();
            g.setColour (c);
            g.fillPath (w);
        };
        wave (-5.0f, true,  pal.back);
        wave (0.0f,  false, pal.front);

        g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::white.withAlpha (0.14f), 203.0f,
                                                           navy.withAlpha (0.22f), 653.0f));
        g.fillRect (113.0f, 203.0f, 254.0f, 450.0f);
        g.restoreState();
    }

    // Side shading for depth
    {
        juce::ColourGradient sh (navy.withAlpha (0.28f), 110.0f, 0.0f, navy.withAlpha (0.34f), 370.0f, 0.0f, false);
        sh.addColour (0.12, navy.withAlpha (0.0f));
        sh.addColour (0.78, navy.withAlpha (0.0f));
        g.setGradientFill (sh);
        g.fillPath (bodyPath);
    }
    g.setColour (juce::Colours::white.withAlpha (0.4f));
    g.fillRoundedRectangle (124.0f, 214.0f, 9.0f, 400.0f, 4.0f);
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.fillRoundedRectangle (352.0f, 214.0f, 4.0f, 400.0f, 2.0f);

    // Label band, splash shape and logo
    g.setColour (pal.label.withAlpha (0.62f));
    g.fillPath (bandPath);

    const auto swooshT = juce::AffineTransform::translation (0.0f, -43.0f);
    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.fillPath (swooshPath, swooshT);
    g.setColour (juce::Colours::black);
    g.strokePath (swooshPath, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), swooshT);

    if (logoImage.isValid())
        g.drawImage (logoImage, juce::Rectangle<float> (130.0f, 371.0f, 220.0f, 110.0f),
                     juce::RectanglePlacement::centred);

    {
        const auto text = "Fat " + juce::String (juce::roundToInt (level)) + "%";
        const juce::Rectangle<float> r (110.0f, 471.0f, 260.0f, 40.0f);
        g.setFont (heavyFont (32.0f));
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawText (text, r.translated (1.5f, 1.5f), juce::Justification::centred);
        g.setColour (juce::Colours::white);
        g.drawText (text, r, juce::Justification::centred);
    }

    // Outline, roof, top face and creases
    g.setColour (outline);
    g.strokePath (bodyPath, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setGradientFill (juce::ColourGradient::vertical (juce::Colour (0xffE4F0FB).withAlpha (0.85f), 112.0f,
                                                       juce::Colour (0xffA9C6E2).withAlpha (0.85f), 224.0f));
    g.fillPath (roofPath);
    g.setColour (outline);
    g.strokePath (roofPath, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (juce::Colour (0xffEEF6FC).withAlpha (0.92f));
    g.fillEllipse (150.0f, 95.0f, 180.0f, 34.0f);
    g.setColour (outline);
    g.drawEllipse (150.0f, 95.0f, 180.0f, 34.0f, 3.0f);

    g.setColour (juce::Colour (0xff7FA3C6));
    g.drawLine (190.0f, 126.0f, 190.0f, 222.0f, 1.5f);
    g.drawLine (290.0f, 126.0f, 290.0f, 222.0f, 1.5f);

    // Neck and cap, centred on the top face
    {
        g.saveState();
        g.addTransform (juce::AffineTransform::translation (0.0f, -14.0f));

        g.setColour (juce::Colour (0xffBCD4EC));
        g.fillPath (neckPath);
        g.setColour (outline);
        g.strokePath (neckPath, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour (pal.cap);
        g.fillPath (capPath);
        g.setColour (pal.ridge);
        for (float x = 212.0f; x < 270.0f; x += 9.0f)
            g.drawLine (x, 79.0f, x, 98.0f, 2.0f);
        g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::white.withAlpha (0.45f), 66.0f,
                                                           juce::Colours::black.withAlpha (0.2f), 107.0f));
        g.fillPath (capPath);
        g.setColour (outline);
        g.strokePath (capPath, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.fillEllipse (200.0f, 59.0f, 80.0f, 14.0f);
        g.setColour (outline);
        g.drawEllipse (200.0f, 59.0f, 80.0f, 14.0f, 3.0f);
        g.restoreState();
    }

    // Pointer showing the milk level
    {
        juce::Path tri;
        tri.addTriangle (102.0f, top, 90.0f, top - 8.0f, 90.0f, top + 8.0f);
        g.setColour (pal.label);
        g.fillPath (tri);
    }
    g.restoreState();

    // ---- Flavour droplet (opens the About window) ----
    if (dropImages[(size_t) flavour].isValid())
        g.drawImage (dropImages[(size_t) flavour], dropRect(), juce::RectanglePlacement::stretchToFit);

    // ---- Gain knob ----
    {
        const float startA = -0.75f * kPi;
        const float norm = juce::jlimit (0.0f, 1.0f, gainDb / 5.0f);
        const float ang = startA + norm * 1.5f * kPi;

        juce::Path track, value;
        track.addCentredArc (gainCx, gainCy, 20.0f, 20.0f, 0.0f, startA, startA + 1.5f * kPi, true);
        g.setColour (juce::Colour (0xffC9D5E2));
        g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (norm > 0.001f)
        {
            value.addCentredArc (gainCx, gainCy, 20.0f, 20.0f, 0.0f, startA, ang, true);
            g.setColour (juce::Colour (0xff1189F0));
            g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        g.setGradientFill (juce::ColourGradient (juce::Colours::white, gainCx - 5.0f, gainCy - 6.0f,
                                                 juce::Colour (0xffC3D0DE), gainCx + 10.0f, gainCy + 12.0f, true));
        g.fillEllipse (gainCx - 14.0f, gainCy - 14.0f, 28.0f, 28.0f);
        g.setColour (juce::Colours::black);
        g.drawEllipse (gainCx - 14.0f, gainCy - 14.0f, 28.0f, 28.0f, 2.0f);
        g.setColour (juce::Colour (0xff1189F0));
        g.drawLine (gainCx, gainCy, gainCx + 10.0f * std::sin (ang), gainCy - 10.0f * std::cos (ang), 3.0f);

        g.setColour (juce::Colour (0xff4A5A6E));
        g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
        g.drawText ("gain", juce::Rectangle<float> (200.0f, 680.0f, 80.0f, 16.0f), juce::Justification::centred);
    }

    // ---- Slider ----
    g.setColour (juce::Colour (0xffE1E9F2));
    g.fillRoundedRectangle (trackX, trackY, trackW, trackH, 20.0f);
    g.setColour (juce::Colour (0xff9AA7B6));
    g.drawRoundedRectangle (trackX, trackY, trackW, trackH, 20.0f, 2.0f);
    g.setColour (juce::Colour (0xff4A4F57));
    g.drawLine (84.0f, 735.5f, 396.0f, 735.5f, 1.0f);

    const float kx = knobMinX + p * (knobMaxX - knobMinX);
    g.setColour (juce::Colour (0xff1189F0));
    g.fillEllipse (kx - 15.0f, knobY - 15.0f, 30.0f, 30.0f);
    g.setColour (juce::Colours::black);
    g.drawEllipse (kx - 15.0f, knobY - 15.0f, 30.0f, 30.0f, 2.0f);

    g.setColour (juce::Colour (0xff4A5A6E));
    g.setFont (juce::Font (juce::FontOptions (14.0f)));
    g.drawText ("0%",   juce::Rectangle<float> (60.0f, 764.0f, 60.0f, 20.0f), juce::Justification::centredLeft);
    g.drawText ("100%", juce::Rectangle<float> (360.0f, 764.0f, 60.0f, 20.0f), juce::Justification::centredRight);

    // ---- Flavour buttons ----
    for (int i = 0; i < 3; ++i)
    {
        const auto& bp = paletteFor (i);
        const auto r = buttonRect (i);
        const bool selected = (flavour == i);
        g.setColour (bp.btnBg);
        g.fillRoundedRectangle (r, 22.0f);
        g.setColour (selected ? juce::Colours::black : juce::Colour (0xff7C8998));
        g.drawRoundedRectangle (r.reduced (selected ? 1.5f : 0.5f), 22.0f, selected ? 3.0f : 1.0f);
        g.setColour (bp.btnFg);
        g.setFont (heavyFont (15.0f));
        g.drawText (bp.name, r, juce::Justification::centred);
    }

    g.setColour (juce::Colour (0xff4A5A6E));
    g.setFont (juce::Font (juce::FontOptions (15.0f)));
    g.drawText ("Drag the milk or the slider", juce::Rectangle<float> (0.0f, 858.0f, 480.0f, 22.0f),
                juce::Justification::centred);
}

void MilkifyAudioProcessorEditor::setLevelFromPosition (juce::Point<float> pt)
{
    float norm = juce::jlimit (0.0f, 1.0f, level / 100.0f);
    if (dragTarget == DragTarget::carton)
        norm = (milkFloorY + groupDy - pt.y) / milkRange;
    else if (dragTarget == DragTarget::slider)
        norm = (pt.x - knobMinX) / (knobMaxX - knobMinX);

    norm = juce::jlimit (0.0f, 1.0f, norm);
    levelAttachment.setValueAsPartOfGesture (norm * 100.0f);
}

void MilkifyAudioProcessorEditor::openAbout()
{
    if (aboutWindow != nullptr)
    {
        aboutWindow->toFront (true);
        return;
    }
    aboutWindow = std::make_unique<milkify::AboutWindow> ([safe = juce::Component::SafePointer<MilkifyAudioProcessorEditor> (this)]
    {
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->closeAbout(); });
    });
}

void MilkifyAudioProcessorEditor::closeAbout()
{
    aboutWindow.reset();
}

void MilkifyAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto pt = e.position;

    if (dropRect().expanded (4.0f).contains (pt))
    {
        openAbout();
        return;
    }

    for (int i = 0; i < 3; ++i)
        if (buttonRect (i).contains (pt))
        {
            flavourAttachment.setValueAsCompleteGesture ((float) i);
            return;
        }

    dragTarget = DragTarget::none;
    if (overGainKnob (pt))                   dragTarget = DragTarget::gain;
    else if (sliderHitRect().contains (pt))  dragTarget = DragTarget::slider;
    else if (cartonHitRect().contains (pt))  dragTarget = DragTarget::carton;

    if (dragTarget == DragTarget::gain)
    {
        gainDragStartY = pt.y;
        gainDragStartValue = gainDb;
        gainAttachment.beginGesture();
    }
    else if (dragTarget != DragTarget::none)
    {
        levelAttachment.beginGesture();
        setLevelFromPosition (pt);
    }
}

void MilkifyAudioProcessorEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragTarget == DragTarget::gain)
    {
        const float v = gainDragStartValue + (gainDragStartY - e.position.y) * (5.0f / 150.0f);
        gainAttachment.setValueAsPartOfGesture (juce::jlimit (0.0f, 5.0f, v));
    }
    else if (dragTarget != DragTarget::none)
    {
        setLevelFromPosition (e.position);
    }
}

void MilkifyAudioProcessorEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragTarget == DragTarget::gain)
        gainAttachment.endGesture();
    else if (dragTarget != DragTarget::none)
        levelAttachment.endGesture();
    dragTarget = DragTarget::none;
}

void MilkifyAudioProcessorEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (overGainKnob (e.position))
        gainAttachment.setValueAsCompleteGesture (0.0f); // double-click resets the gain
}

void MilkifyAudioProcessorEditor::mouseMove (const juce::MouseEvent& e)
{
    const auto pt = e.position;
    auto cur = juce::MouseCursor::NormalCursor;

    if (dropRect().expanded (4.0f).contains (pt))
        cur = juce::MouseCursor::PointingHandCursor;
    for (int i = 0; i < 3; ++i)
        if (buttonRect (i).contains (pt))
            cur = juce::MouseCursor::PointingHandCursor;

    if (cur == juce::MouseCursor::NormalCursor)
    {
        if (overGainKnob (pt))                   cur = juce::MouseCursor::UpDownResizeCursor;
        else if (sliderHitRect().contains (pt))  cur = juce::MouseCursor::LeftRightResizeCursor;
        else if (cartonHitRect().contains (pt))  cur = juce::MouseCursor::UpDownResizeCursor;
    }
    setMouseCursor (cur);
}
