#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cmath>

//==============================================================================
//  VOICE RACK PRO - estilo visual retro analogico, 100 % procedural
//  (sin imagenes externas): perillas, switches, LEDs, VU, tornillos...
//==============================================================================
namespace vrp::ui
{
namespace col
{
    inline const juce::Colour chassis      { 0xff38352C };
    inline const juce::Colour chassisLight { 0xff4A463B };
    inline const juce::Colour chassisDark  { 0xff26241E };
    inline const juce::Colour panelDark    { 0xff2E2B24 };
    inline const juce::Colour cream        { 0xffE6DEC8 };
    inline const juce::Colour gold         { 0xffC9A961 };
    inline const juce::Colour amber        { 0xffFFA83A };
    inline const juce::Colour green        { 0xff5CE06B };
    inline const juce::Colour cyan         { 0xff49D6E8 };
    inline const juce::Colour blue         { 0xff4C8BFF };
    inline const juce::Colour red          { 0xffFF4B3A };
}

inline juce::Font makeFont (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

//==============================================================================
//  Primitivas de dibujo
//==============================================================================
inline void drawScrew (juce::Graphics& g, juce::Point<float> c, float r = 6.0f, float angle = 0.6f)
{
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (c.x - r, c.y - r + 1.5f, r * 2.0f, r * 2.0f);

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffC4BFAF), c.x - r * 0.4f, c.y - r * 0.5f,
                                             juce::Colour (0xff3F3C34), c.x + r, c.y + r, true));
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);

    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);

    const float dx = std::cos (angle) * r * 0.7f;
    const float dy = std::sin (angle) * r * 0.7f;
    g.setColour (juce::Colour (0xff1D1B16));
    g.drawLine (c.x - dx, c.y - dy, c.x + dx, c.y + dy, 1.8f);
}

inline void drawLed (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour, bool on)
{
    if (on)
    {
        for (int i = 3; i >= 1; --i)
        {
            const float rr = r * (1.0f + 0.6f * (float) i);
            g.setColour (colour.withAlpha (0.07f * (float) (4 - i)));
            g.fillEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f);
        }
    }

    const auto body = on ? colour : colour.withMultipliedBrightness (0.28f).withMultipliedSaturation (0.7f);
    g.setGradientFill (juce::ColourGradient (body.brighter (on ? 0.9f : 0.2f), c.x - r * 0.3f, c.y - r * 0.4f,
                                             body.darker (0.3f), c.x + r, c.y + r, true));
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);

    g.setColour (juce::Colours::black.withAlpha (0.65f));
    g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);
}

inline void drawMetalPlate (juce::Graphics& g, juce::Rectangle<float> r, float corner,
                            juce::Colour top, juce::Colour bottom, bool pressed = false)
{
    if (pressed)
        std::swap (top, bottom);

    g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, corner);

    g.setColour (juce::Colours::white.withAlpha (pressed ? 0.04f : 0.12f));
    g.drawRoundedRectangle (r.reduced (1.0f), corner, 1.0f);

    g.setColour (juce::Colour (0xff15140F));
    g.drawRoundedRectangle (r, corner, 1.2f);
}

inline void drawBrushedLines (juce::Graphics& g, juce::Rectangle<float> r, float alpha = 0.03f)
{
    g.setColour (juce::Colours::white.withAlpha (alpha));
    for (float y = r.getY() + 2.0f; y < r.getBottom(); y += 3.0f)
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
}

//==============================================================================
//  Look and Feel
//==============================================================================
class RackLookAndFeel : public juce::LookAndFeel_V4
{
public:
    RackLookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId, col::chassisDark);
        setColour (juce::PopupMenu::textColourId, col::cream);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::gold.darker (0.3f));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);

        setColour (juce::TextButton::textColourOffId, col::cream);
        setColour (juce::TextButton::textColourOnId, col::amber);
        setColour (juce::TextButton::buttonColourId, col::chassisLight);
        setColour (juce::TextButton::buttonOnColourId, col::amber);

        setColour (juce::BubbleComponent::backgroundColourId, col::chassisDark);
        setColour (juce::BubbleComponent::outlineColourId, col::gold);
        setColour (juce::TooltipWindow::textColourId, col::cream);
    }

    //==========================================================================
    //  Perillas
    //==========================================================================
    struct KnobSpec
    {
        juce::Colour light, dark, pointer, tick, glow;
        bool hasGlow = false;
    };

    static KnobSpec specFor (int style)
    {
        const auto cream = col::cream;
        switch (style)
        {
            case 1:  return { juce::Colour (0xffC2A47C), juce::Colour (0xff5C4630), juce::Colour (0xff231A10), cream, {}, false };
            case 2:  return { juce::Colour (0xff6A4331), juce::Colour (0xff1E110B), cream, cream, {}, false };
            case 3:  return { juce::Colour (0xffF0EDE4), juce::Colour (0xff7C7970), juce::Colour (0xff222222), cream, {}, false };
            case 4:  return { juce::Colour (0xffE0A07A), juce::Colour (0xff7A3E24), juce::Colour (0xff35190C), cream, {}, false };
            case 5:  return { juce::Colour (0xffFFF8E2), juce::Colour (0xffBDB394), juce::Colour (0xff2A2A2A), col::cyan.brighter (0.3f), col::cyan, true };
            case 6:  return { juce::Colour (0xffE9D090), juce::Colour (0xff7B6532), juce::Colour (0xff201A0C), cream, {}, false };
            case 7:  return { juce::Colour (0xff5E5A53), juce::Colour (0xff1A1917), cream, cream, {}, false };
            case 8:  return { juce::Colour (0xffDDD5C0), juce::Colour (0xff7E7766), juce::Colour (0xff2B2620), cream, {}, false };
            default: return { juce::Colour (0xff545454), juce::Colour (0xff0F0F0F), cream, cream, {}, false };
        }
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider& slider) override
    {
        const int style = (int) slider.getProperties().getWithDefault ("knobStyle", 0);
        const auto spec = specFor (style);

        const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
        const auto c = bounds.getCentre();
        const float R = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const float body = R * 0.70f;
        const float angle = startAngle + sliderPos * (endAngle - startAngle);

        // --- Halo (Fresh Air)
        if (spec.hasGlow)
        {
            for (int i = 0; i < 7; ++i)
            {
                const float rr = body * 1.04f + (float) i * 1.6f;
                g.setColour (spec.glow.withAlpha (0.28f - 0.035f * (float) i));
                g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 1.6f);
            }
        }

        // --- Marcas de escala
        const int numTicks = 11;
        const float tickOut = R * 0.97f, tickIn = R * (R > 30.0f ? 0.82f : 0.78f);
        for (int i = 0; i < numTicks; ++i)
        {
            const float t = (float) i / (float) (numTicks - 1);
            const float a = startAngle + t * (endAngle - startAngle);
            const bool lit = t <= sliderPos + 0.001f;
            g.setColour (spec.tick.withAlpha (lit ? 0.95f : 0.45f));
            g.drawLine (c.x + std::sin (a) * tickIn, c.y - std::cos (a) * tickIn,
                        c.x + std::sin (a) * tickOut, c.y - std::cos (a) * tickOut, R > 30.0f ? 1.6f : 1.2f);
        }

        // --- Sombra
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillEllipse (c.x - body, c.y - body + body * 0.10f, body * 2.0f, body * 2.0f);

        // --- Anillo exterior (aro estriado)
        g.setGradientFill (juce::ColourGradient (spec.dark.brighter (0.5f), c.x - body * 0.6f, c.y - body * 0.8f,
                                                 spec.dark.darker (0.6f), c.x + body * 0.7f, c.y + body, false));
        g.fillEllipse (c.x - body, c.y - body, body * 2.0f, body * 2.0f);

        const int flutes = R > 30.0f ? 36 : 24;
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        for (int i = 0; i < flutes; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / (float) flutes;
            g.drawLine (c.x + std::sin (a) * body * 0.90f, c.y - std::cos (a) * body * 0.90f,
                        c.x + std::sin (a) * body * 0.99f, c.y - std::cos (a) * body * 0.99f, 1.0f);
        }

        // --- Cara superior
        const float face = body * 0.88f;
        g.setGradientFill (juce::ColourGradient (spec.light, c.x - face * 0.35f, c.y - face * 0.45f,
                                                 spec.dark, c.x + face * 0.8f, c.y + face * 0.9f, true));
        g.fillEllipse (c.x - face, c.y - face, face * 2.0f, face * 2.0f);

        // Surcos concentricos (aluminio cepillado)
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        for (int i = 1; i <= 3; ++i)
        {
            const float rr = face * (0.25f * (float) i + 0.08f);
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 0.8f);
        }

        // Brillo especular
        juce::Path shine;
        shine.addCentredArc (c.x, c.y, face * 0.84f, face * 0.84f, 0.0f,
                             juce::degreesToRadians (-70.0f), juce::degreesToRadians (-10.0f), true);
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.strokePath (shine, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawEllipse (c.x - body, c.y - body, body * 2.0f, body * 2.0f, 1.0f);

        // --- Indicador
        const float thick = std::max (2.0f, body * 0.10f);
        juce::Path p;
        p.startNewSubPath (c.x + std::sin (angle) * face * 0.30f, c.y - std::cos (angle) * face * 0.30f);
        p.lineTo (c.x + std::sin (angle) * face * 0.90f, c.y - std::cos (angle) * face * 0.90f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.strokePath (p, juce::PathStrokeType (thick + 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                      juce::AffineTransform::translation (0.0f, 1.0f));
        g.setColour (spec.pointer);
        g.strokePath (p, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    //==========================================================================
    //  Sliders lineales (INPUT / OUTPUT)
    //==========================================================================
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float, float, juce::Slider::SliderStyle, juce::Slider&) override
    {
        const float cy = (float) y + (float) height * 0.5f;
        const float left = (float) x + 6.0f, right = (float) (x + width) - 6.0f;

        // Marcas
        g.setColour (col::cream.withAlpha (0.35f));
        for (int i = 0; i <= 10; ++i)
        {
            const float tx = left + (right - left) * (float) i / 10.0f;
            const float len = (i % 5 == 0) ? 6.0f : 3.5f;
            g.drawLine (tx, cy - 11.0f - len + 4.0f, tx, cy - 11.0f, 1.0f);
            g.drawLine (tx, cy + 11.0f, tx, cy + 11.0f + len - 4.0f, 1.0f);
        }

        // Ranura
        const juce::Rectangle<float> slot (left, cy - 3.0f, right - left, 6.0f);
        g.setColour (juce::Colour (0xff12110D));
        g.fillRoundedRectangle (slot, 3.0f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (slot, 3.0f, 1.0f);
        g.setColour (col::gold.withAlpha (0.55f));
        g.fillRoundedRectangle (slot.withRight (sliderPos).reduced (1.0f, 1.5f), 2.0f);

        // Tirador metalico
        const juce::Rectangle<float> cap (sliderPos - 8.0f, cy - 14.0f, 16.0f, 28.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (cap.translated (1.0f, 2.0f), 3.0f);
        drawMetalPlate (g, cap, 3.0f, juce::Colour (0xffB9B5A8), juce::Colour (0xff59564C));
        g.setColour (juce::Colour (0xff1B1A16));
        g.drawLine (sliderPos, cap.getY() + 4.0f, sliderPos, cap.getBottom() - 4.0f, 2.0f);
        g.setColour (col::cream.withAlpha (0.85f));
        g.drawLine (sliderPos - 0.5f, cap.getY() + 4.0f, sliderPos - 0.5f, cap.getBottom() - 4.0f, 0.8f);
    }

    //==========================================================================
    //  Botones de texto (PRESETS / OVERSAMPLING / BYPASS)
    //==========================================================================
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return makeFont (9.5f, true); }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                               bool highlighted, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = b.getToggleState();

        drawMetalPlate (g, r, 3.0f,
                        juce::Colour (highlighted ? 0xff66624F : 0xff58544A),
                        juce::Colour (0xff35322A), down);

        if (on)
        {
            const auto glow = b.findColour (juce::TextButton::buttonOnColourId);
            g.setColour (glow.withAlpha (0.20f));
            g.fillRoundedRectangle (r.reduced (1.5f), 2.5f);
            g.setColour (glow.withAlpha (0.9f));
            g.drawRoundedRectangle (r, 3.0f, 1.4f);
        }
    }

    //==========================================================================
    //  Interruptores / LEDs (ToggleButton con propiedad "kind")
    //==========================================================================
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool down) override
    {
        const auto kind = b.getProperties()["kind"].toString();
        const auto led = juce::Colour::fromString (b.getProperties().getWithDefault ("led", "ffffa83a").toString());
        const bool on = b.getToggleState();
        const auto area = b.getLocalBounds().toFloat();

        if (kind == "power")
            drawPowerSwitch (g, area, led, on, highlighted);
        else if (kind == "slide")
            drawSlideSwitch (g, area, b.getProperties()["left"].toString(), b.getProperties()["right"].toString(), on);
        else
            drawLedButton (g, area, b.getButtonText(), led, on, highlighted || down);
    }

    static void drawPowerSwitch (juce::Graphics& g, juce::Rectangle<float> b, juce::Colour led, bool on, bool hover)
    {
        const float cx = b.getCentreX();

        drawLed (g, { cx, b.getY() + 7.0f }, 4.6f, led, on);

        g.setFont (makeFont (10.0f, true));
        g.setColour (col::cream.withAlpha (on ? 0.95f : 0.50f));
        g.drawText ("ON", juce::Rectangle<float> (b.getX(), b.getY() + 15.0f, b.getWidth(), 12.0f),
                    juce::Justification::centred, false);

        const float baseY = b.getY() + b.getHeight() * 0.52f;
        const float tipY = baseY + (on ? -17.0f : 17.0f);

        // Base hexagonal
        juce::Path hex;
        hex.addPolygon ({ cx, baseY }, 6, 11.0f, juce::degreesToRadians (30.0f));
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillPath (hex, juce::AffineTransform::translation (0.0f, 1.5f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffCFCBBE), cx - 8.0f, baseY - 9.0f,
                                                 juce::Colour (0xff4B483F), cx + 8.0f, baseY + 9.0f, false));
        g.fillPath (hex);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.strokePath (hex, juce::PathStrokeType (1.0f));

        // Palanca
        juce::Path lever;
        lever.startNewSubPath (cx, baseY);
        lever.lineTo (cx, tipY);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.strokePath (lever, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colour (hover ? 0xffDAD6C8 : 0xffBDB9AB));
        g.strokePath (lever, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawLine (cx - 1.0f, baseY, cx - 1.0f, tipY, 1.0f);

        const auto tip = on ? led.interpolatedWith (juce::Colour (0xffD8D4C6), 0.55f) : juce::Colour (0xff8C887B);
        g.setGradientFill (juce::ColourGradient (tip.brighter (0.6f), cx - 2.0f, tipY - 2.5f,
                                                 tip.darker (0.5f), cx + 3.0f, tipY + 3.0f, true));
        g.fillEllipse (cx - 5.0f, tipY - 5.0f, 10.0f, 10.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawEllipse (cx - 5.0f, tipY - 5.0f, 10.0f, 10.0f, 1.0f);

        g.setColour (col::cream.withAlpha (on ? 0.50f : 0.95f));
        g.drawText ("OFF", juce::Rectangle<float> (b.getX(), b.getBottom() - 15.0f, b.getWidth(), 12.0f),
                    juce::Justification::centred, false);
    }

    static void drawSlideSwitch (juce::Graphics& g, juce::Rectangle<float> b,
                                 const juce::String& left, const juce::String& right, bool on)
    {
        const float pillW = 28.0f, pillH = 13.0f, gap = 6.0f;
        const float textW = (b.getWidth() - pillW - gap * 2.0f) * 0.5f;
        const float cy = b.getCentreY();

        g.setFont (makeFont (9.5f, true));
        g.setColour (col::cream.withAlpha (on ? 0.45f : 1.0f));
        g.drawText (left, juce::Rectangle<float> (b.getX(), cy - 8.0f, textW, 16.0f), juce::Justification::centredRight, false);
        g.setColour (col::cream.withAlpha (on ? 1.0f : 0.45f));
        g.drawText (right, juce::Rectangle<float> (b.getRight() - textW, cy - 8.0f, textW, 16.0f), juce::Justification::centredLeft, false);

        const juce::Rectangle<float> pill (b.getX() + textW + gap, cy - pillH * 0.5f, pillW, pillH);
        g.setColour (juce::Colour (0xff12110D));
        g.fillRoundedRectangle (pill, pillH * 0.5f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (pill, pillH * 0.5f, 1.0f);

        const float tx = on ? pill.getRight() - pillH * 0.5f : pill.getX() + pillH * 0.5f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffD6D2C4), tx - 3.0f, cy - 4.0f,
                                                 juce::Colour (0xff55524A), tx + 3.0f, cy + 5.0f, true));
        g.fillEllipse (tx - pillH * 0.5f + 1.0f, cy - pillH * 0.5f + 1.0f, pillH - 2.0f, pillH - 2.0f);
    }

    static void drawLedButton (juce::Graphics& g, juce::Rectangle<float> b, const juce::String& text,
                               juce::Colour led, bool on, bool hot)
    {
        drawLed (g, { b.getX() + 8.0f, b.getCentreY() }, 4.6f, led, on);
        g.setFont (makeFont (10.0f, true));
        g.setColour (col::cream.withAlpha (hot ? 1.0f : (on ? 0.95f : 0.7f)));
        g.drawText (text, b.withTrimmedLeft (19.0f), juce::Justification::centredLeft, false);
    }

    void drawLabel (juce::Graphics& g, juce::Label& l) override
    {
        g.setColour (l.findColour (juce::Label::textColourId));
        g.setFont (l.getFont());
        g.drawText (l.getText(), l.getLocalBounds(), l.getJustificationType(), false);
    }
};

//==============================================================================
//  Medidor VU analogico
//==============================================================================
class VuMeter : public juce::Component
{
public:
    explicit VuMeter (juce::String labelText) : label (std::move (labelText)) { setInterceptsMouseClicks (false, false); }

    /** Nivel RMS en dBFS. 0 VU = -18 dBFS. */
    void setLevelDb (float db)
    {
        const float target = juce::jlimit (0.0f, 1.0f, (db + 18.0f + 20.0f) / 23.0f);
        pos += 0.30f * (target - pos);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        auto labelArea = b.removeFromBottom (15.0f);
        b = b.reduced (2.0f, 1.0f);

        // Bisel
        g.setColour (juce::Colour (0xff12110D));
        g.fillRoundedRectangle (b, 5.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawRoundedRectangle (b.reduced (0.5f), 5.0f, 1.0f);

        const auto face = b.reduced (4.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffF3E9C1), face.getX(), face.getY(),
                                                 juce::Colour (0xffD6C58A), face.getX(), face.getBottom(), false));
        g.fillRoundedRectangle (face, 3.0f);

        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (face.toNearestInt());

            const float h = face.getHeight();
            const float px = face.getCentreX();
            const float py = face.getBottom() + 0.20f * h;
            const float rad = 1.2f * h;
            const float span = juce::degreesToRadians (44.0f);

            auto angleFor = [span] (float vu)
            {
                const float t = juce::jlimit (0.0f, 1.0f, (vu + 20.0f) / 23.0f);
                return -span + t * 2.0f * span;
            };

            // Arco y zona roja
            juce::Path arc, redArc;
            arc.addCentredArc (px, py, rad * 0.88f, rad * 0.88f, 0.0f, angleFor (-20.0f), angleFor (0.0f), true);
            redArc.addCentredArc (px, py, rad * 0.88f, rad * 0.88f, 0.0f, angleFor (0.0f), angleFor (3.0f), true);
            g.setColour (juce::Colour (0xff3A2E1C));
            g.strokePath (arc, juce::PathStrokeType (1.1f));
            g.setColour (juce::Colour (0xffC0392B));
            g.strokePath (redArc, juce::PathStrokeType (2.6f));

            static const float ticks[] = { -20.0f, -10.0f, -7.0f, -5.0f, -3.0f, -2.0f, -1.0f, 0.0f, 1.0f, 2.0f, 3.0f };
            for (float vu : ticks)
            {
                const float a = angleFor (vu);
                const bool major = (vu == -20.0f || vu == -10.0f || vu == -5.0f || vu == 0.0f || vu == 3.0f);
                const float r1 = rad * (major ? 0.78f : 0.82f), r2 = rad * 0.88f;
                g.setColour (vu >= 0.0f ? juce::Colour (0xffC0392B) : juce::Colour (0xff3A2E1C));
                g.drawLine (px + std::sin (a) * r1, py - std::cos (a) * r1,
                            px + std::sin (a) * r2, py - std::cos (a) * r2, major ? 1.3f : 0.9f);
            }

            g.setFont (makeFont (11.0f, true));
            g.setColour (juce::Colour (0xff3A2E1C).withAlpha (0.85f));
            g.drawText ("VU", juce::Rectangle<float> (face.getX(), face.getY() + h * 0.40f, face.getWidth(), 14.0f),
                        juce::Justification::centred, false);

            // Aguja
            const float a = -span + pos * 2.0f * span;
            const float len = rad * 0.90f;
            g.setColour (juce::Colours::black.withAlpha (0.25f));
            g.drawLine (px + 1.0f, py + 1.0f, px + std::sin (a) * len + 1.0f, py - std::cos (a) * len + 1.0f, 1.4f);
            g.setColour (juce::Colour (0xff2A1A12));
            g.drawLine (px, py, px + std::sin (a) * len, py - std::cos (a) * len, 1.4f);

            // Reflejo del cristal
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.28f), face.getX(), face.getY(),
                                                     juce::Colours::white.withAlpha (0.0f), face.getX(), face.getCentreY() + 4.0f, false));
            g.fillRect (face);
        }

        g.setFont (makeFont (10.0f, true));
        g.setColour (col::cream);
        g.drawText (label, labelArea, juce::Justification::centred, false);
    }

private:
    juce::String label;
    float pos = 0.0f;
};

//==============================================================================
//  Tira de LEDs de Gain Reduction (De-Esser)
//==============================================================================
class LedStrip : public juce::Component
{
public:
    LedStrip() { setInterceptsMouseClicks (false, false); }

    void setGrDb (float gr)
    {
        value = std::max (gr, value * 0.88f);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        auto strip = b.removeFromTop (14.0f);

        g.setColour (juce::Colour (0xff15140F));
        g.fillRoundedRectangle (strip, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawRoundedRectangle (strip.reduced (0.5f), 3.0f, 1.0f);

        const int n = 10;
        const int lit = juce::roundToInt (juce::jlimit (0.0f, 1.0f, value / 12.0f) * (float) n);
        const float cw = (strip.getWidth() - 8.0f) / (float) n;

        for (int i = 0; i < n; ++i)
        {
            const juce::Rectangle<float> r (strip.getX() + 4.0f + cw * (float) i + 1.0f, strip.getY() + 3.0f, cw - 2.0f, strip.getHeight() - 6.0f);
            const auto c = i >= 7 ? col::red : col::amber;
            const bool on = i < lit;
            g.setColour (on ? c : c.withMultipliedBrightness (0.25f).withAlpha (0.8f));
            g.fillRoundedRectangle (r, 1.5f);
            if (on)
            {
                g.setColour (c.withAlpha (0.25f));
                g.fillRoundedRectangle (r.expanded (1.5f), 2.5f);
            }
        }

        g.setFont (makeFont (10.0f, true));
        g.setColour (col::cream);
        g.drawText ("GR", b, juce::Justification::centredTop, false);
    }

private:
    float value = 0.0f;
};

//==============================================================================
//  Barra vertical de Gain Reduction (Compresor)
//==============================================================================
class BarMeter : public juce::Component
{
public:
    BarMeter() { setInterceptsMouseClicks (false, false); }

    void setGrDb (float gr)
    {
        value = std::max (gr, value * 0.90f);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        auto bottom = b.removeFromBottom (15.0f);
        const auto bar = juce::Rectangle<float> (b.getX() + 2.0f, b.getY(), 14.0f, b.getHeight());

        g.setColour (juce::Colour (0xff15140F));
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawRoundedRectangle (bar.reduced (0.5f), 3.0f, 1.0f);

        const int n = 16;
        const float maxDb = 24.0f;
        const int lit = juce::roundToInt (juce::jlimit (0.0f, 1.0f, value / maxDb) * (float) n);
        const float segH = (bar.getHeight() - 6.0f) / (float) n;

        for (int i = 0; i < n; ++i)
        {
            const juce::Rectangle<float> r (bar.getX() + 3.0f, bar.getY() + 3.0f + segH * (float) i + 0.5f, bar.getWidth() - 6.0f, segH - 1.5f);
            const auto c = i < 8 ? col::amber : (i < 12 ? juce::Colour (0xffFF7A2A) : col::red);
            const bool on = i < lit;
            g.setColour (on ? c : c.withMultipliedBrightness (0.22f));
            g.fillRect (r);
        }

        // Escala
        g.setFont (makeFont (9.0f));
        g.setColour (col::cream.withAlpha (0.8f));
        static const char* labels[] = { "0", "-3", "-6", "-12", "-18", "-24" };
        static const float values[] = { 0.0f, 3.0f, 6.0f, 12.0f, 18.0f, 24.0f };
        for (int i = 0; i < 6; ++i)
        {
            const float yy = bar.getY() + 3.0f + (bar.getHeight() - 6.0f) * values[i] / maxDb;
            g.drawText (labels[i], juce::Rectangle<float> (bar.getRight() + 3.0f, yy - 6.0f, 24.0f, 12.0f),
                        juce::Justification::centredLeft, false);
        }

        g.setFont (makeFont (10.0f, true));
        g.setColour (col::cream);
        g.drawText ("GR", bottom.withX (bar.getX() - 4.0f).withWidth (bar.getWidth() + 8.0f), juce::Justification::centred, false);
    }

private:
    float value = 0.0f;
};

//==============================================================================
//  Mini curva del De-Harsher
//==============================================================================
class CurveDisplay : public juce::Component
{
public:
    CurveDisplay() { setInterceptsMouseClicks (false, false); }

    void setAmount (float a)
    {
        if (std::abs (a - amount) > 0.001f)
        {
            amount = a;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (juce::Colour (0xff15140F));
        g.fillRoundedRectangle (b, 3.0f);
        g.setColour (juce::Colour (0xff6B6656));
        g.drawRoundedRectangle (b, 3.0f, 1.2f);

        g.setColour (juce::Colours::white.withAlpha (0.06f));
        for (int i = 1; i < 4; ++i)
            g.drawHorizontalLine ((int) (b.getY() + b.getHeight() * (float) i / 4.0f), b.getX() + 2.0f, b.getRight() - 2.0f);

        const auto area = b.reduced (5.0f);
        juce::Path p;
        const int steps = 40;
        for (int i = 0; i <= steps; ++i)
        {
            const float t = (float) i / (float) steps;
            // transferencia con "rodilla": por encima del umbral la pendiente baja segun la cantidad
            const float knee = 0.45f;
            const float slope = 1.0f - 0.65f * amount;
            const float y = t < knee ? t : knee + (t - knee) * slope;
            const float px = area.getX() + t * area.getWidth();
            const float py = area.getBottom() - y * area.getHeight();
            if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
        }
        g.setColour (col::gold);
        g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

private:
    float amount = 0.4f;
};

//==============================================================================
//  Selector discreto ligado a un parametro de tipo Choice
//    - modeButtons: LEAD | AD-LIB | BG VOCALS
//    - hpfSwitch:   palanca vertical de 3 posiciones (LOW CUT / HPF)
//==============================================================================
class ChoiceSelector : public juce::Component
{
public:
    enum class Kind { modeButtons, hpfSwitch };

    ChoiceSelector (juce::RangedAudioParameter& param, Kind k, juce::StringArray itemLabels)
        : kind (k),
          labels (std::move (itemLabels)),
          attachment (param, [this] (float v) { index = juce::roundToInt (v); repaint(); })
    {
        attachment.sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void paint (juce::Graphics& g) override
    {
        if (kind == Kind::modeButtons)
            paintModes (g);
        else
            paintHpf (g);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        int newIndex = index;
        const int n = labels.size();

        if (kind == Kind::modeButtons)
        {
            newIndex = juce::jlimit (0, n - 1, (int) (e.position.x / ((float) getWidth() / (float) n)));
        }
        else
        {
            const float rowH = 18.0f;
            const int row = juce::jlimit (0, n - 1, (int) ((e.position.y - 3.0f) / rowH));
            newIndex = (n - 1) - row;   // arriba = valor mas alto (120 Hz)
        }

        if (newIndex != index)
            attachment.setValueAsCompleteGesture ((float) newIndex);
    }

private:
    void paintModes (juce::Graphics& g)
    {
        const int n = labels.size();
        const float gap = 6.0f;
        const float w = ((float) getWidth() - gap * (float) (n - 1)) / (float) n;

        for (int i = 0; i < n; ++i)
        {
            const auto r = juce::Rectangle<float> ((w + gap) * (float) i, 0.0f, w, (float) getHeight()).reduced (1.0f);
            const bool on = i == index;

            drawMetalPlate (g, r, 5.0f, juce::Colour (0xff4E4A3F), juce::Colour (0xff2E2B24), on);
            if (on)
            {
                g.setColour (col::amber.withAlpha (0.16f));
                g.fillRoundedRectangle (r.reduced (1.5f), 4.0f);
                g.setColour (col::amber.withAlpha (0.85f));
                g.drawRoundedRectangle (r, 5.0f, 1.4f);
            }

            drawLed (g, { r.getX() + 13.0f, r.getCentreY() }, 4.4f, col::amber, on);

            g.setFont (makeFont (12.5f, true));
            g.setColour (col::cream.withAlpha (on ? 1.0f : 0.78f));
            g.drawText (labels[i], r.withTrimmedLeft (22.0f), juce::Justification::centred, false);
        }
    }

    void paintHpf (juce::Graphics& g)
    {
        const int n = labels.size();
        const float rowH = 18.0f;
        const float trackX = (float) getWidth() - 20.0f;

        // Pista
        const juce::Rectangle<float> track (trackX - 5.0f, 3.0f + rowH * 0.5f - 4.0f, 10.0f, rowH * (float) (n - 1) + 8.0f);
        g.setColour (juce::Colour (0xff12110D));
        g.fillRoundedRectangle (track, 5.0f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (track, 5.0f, 1.0f);

        g.setFont (makeFont (10.0f));
        for (int row = 0; row < n; ++row)
        {
            const int itemIndex = (n - 1) - row;
            const float cy = 3.0f + rowH * ((float) row + 0.5f);
            const bool active = itemIndex == index;

            g.setColour (col::cream.withAlpha (active ? 1.0f : 0.55f));
            g.drawText (labels[itemIndex], juce::Rectangle<float> (0.0f, cy - 8.0f, trackX - 12.0f, 16.0f),
                        juce::Justification::centredRight, false);

            if (active)
            {
                g.setColour (juce::Colours::black.withAlpha (0.5f));
                g.fillEllipse (trackX - 8.0f, cy - 7.0f, 16.0f, 16.0f);
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xffE2DED0), trackX - 4.0f, cy - 6.0f,
                                                         juce::Colour (0xff55524A), trackX + 6.0f, cy + 7.0f, true));
                g.fillEllipse (trackX - 7.0f, cy - 8.0f, 14.0f, 14.0f);
                g.setColour (juce::Colours::black.withAlpha (0.7f));
                g.drawEllipse (trackX - 7.0f, cy - 8.0f, 14.0f, 14.0f, 1.0f);
            }
        }

        g.setFont (makeFont (9.5f, true));
        g.setColour (col::cream);
        g.drawText ("LOW CUT / HPF", juce::Rectangle<float> (0.0f, (float) getHeight() - 16.0f, (float) getWidth(), 14.0f),
                    juce::Justification::centred, false);
    }

    Kind kind;
    juce::StringArray labels;
    int index = 0;
    juce::ParameterAttachment attachment;
};

//==============================================================================
//  Perilla con etiquetas, ligada a un parametro
//==============================================================================
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& apvts, const char* paramId,
          juce::String captionText, juce::String subText, int knobStyle, int sliderSize,
          juce::Component* popupParent)
        : caption (std::move (captionText)), sub (std::move (subText)), size (sliderSize)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                    juce::MathConstants<float>::pi * 2.75f, true);
        slider.setMouseDragSensitivity (200);
        slider.getProperties().set ("knobStyle", knobStyle);
        slider.setPopupDisplayEnabled (true, false, popupParent);
        addAndMakeVisible (slider);

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);

        if (auto* param = apvts.getParameter (paramId))
            slider.setDoubleClickReturnValue (true, (double) param->convertFrom0to1 (param->getDefaultValue()));
    }

    void resized() override
    {
        slider.setBounds ((getWidth() - size) / 2, 0, size, size);
    }

    void paint (juce::Graphics& g) override
    {
        const bool small = size < 60;
        g.setColour (col::cream);
        g.setFont (makeFont (small ? 9.5f : 12.0f, true));
        g.drawText (caption, 0, size + (small ? -1 : 1), getWidth(), 14, juce::Justification::centred, false);

        if (sub.isNotEmpty())
        {
            g.setColour (col::cream.withAlpha (0.65f));
            g.setFont (makeFont (9.5f));
            g.drawText (sub, 0, size + 14, getWidth(), 12, juce::Justification::centred, false);
        }
    }

private:
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String caption, sub;
    int size;
};

}   // namespace vrp::ui
