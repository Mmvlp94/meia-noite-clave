#pragma once
// =============================================================================
//  MNKit - kit visual da colecao Meia Noite Producoes
//  Cores da marca, fontes embutidas (Bebas Neue + Inter, licenca OFL),
//  knobs modernos, botoes, cabecalho e paineis.
//  Esta pasta e copiada igual para cada plugin da colecao.
//  v1.1: arco dos knobs bipolares sai do zero (ver setupKnob / setArcOrigin)
// =============================================================================
#include <JuceHeader.h>
#include "MNKitBinary.h"

namespace mn
{
    namespace colours
    {
        const juce::Colour gold   (0xffc8a252);
        const juce::Colour dark   (0xff1c130e);
        const juce::Colour cream  (0xfff4e1c0);
        const juce::Colour panel  (0xff241a14);
        const juce::Colour track  (0xff3a2d24);
        const juce::Colour line   = gold.withAlpha (0.28f);
    }

    struct Fonts
    {
        juce::Typeface::Ptr bebas, inter, interSemi;

        Fonts()
        {
            bebas     = juce::Typeface::createSystemTypefaceFor (MNKitBinary::BebasNeueRegular_ttf, MNKitBinary::BebasNeueRegular_ttfSize);
            inter     = juce::Typeface::createSystemTypefaceFor (MNKitBinary::InterRegular_ttf,     MNKitBinary::InterRegular_ttfSize);
            interSemi = juce::Typeface::createSystemTypefaceFor (MNKitBinary::InterSemiBold_ttf,    MNKitBinary::InterSemiBold_ttfSize);
        }

        static Fonts& get() { static Fonts f; return f; }
    };

    inline juce::Font title (float h)    { return juce::Font (juce::FontOptions (Fonts::get().bebas).withHeight (h)); }
    inline juce::Font body (float h)     { return juce::Font (juce::FontOptions (Fonts::get().inter).withHeight (h)); }
    inline juce::Font bodySemi (float h) { return juce::Font (juce::FontOptions (Fonts::get().interSemi).withHeight (h)); }

    // -------------------------------------------------------------------------
    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel()
        {
            using namespace colours;
            setColour (juce::ResizableWindow::backgroundColourId, dark);
            setColour (juce::Label::textColourId, cream);
            setColour (juce::TextButton::textColourOffId, cream);
            setColour (juce::TextButton::textColourOnId, dark);
            setColour (juce::ComboBox::backgroundColourId, panel);
            setColour (juce::ComboBox::textColourId, cream);
            setColour (juce::ComboBox::outlineColourId, line);
            setColour (juce::ComboBox::arrowColourId, gold);
            setColour (juce::PopupMenu::backgroundColourId, panel);
            setColour (juce::PopupMenu::textColourId, cream);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, gold);
            setColour (juce::PopupMenu::highlightedTextColourId, dark);
            setColour (juce::TextEditor::backgroundColourId, panel);
            setColour (juce::TextEditor::textColourId, cream);
            setColour (juce::TextEditor::outlineColourId, line);
            setColour (juce::TextEditor::focusedOutlineColourId, gold);
            setColour (juce::TextEditor::highlightColourId, gold.withAlpha (0.35f));
            setColour (juce::CaretComponent::caretColourId, gold);
            setColour (juce::ScrollBar::thumbColourId, gold.withAlpha (0.4f));
            setColour (juce::ToggleButton::textColourId, cream);
            setColour (juce::ToggleButton::tickColourId, gold);
        }

        juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override
        {
            if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
                return f.isBold() ? Fonts::get().interSemi : Fonts::get().inter;
            return LookAndFeel_V4::getTypefaceForFont (f);
        }

        // Knob moderno: anel fino, arco dourado com brilho, ponto creme e valor no centro
        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                               float startA, float endA, juce::Slider& s) override
        {
            using namespace colours;
            auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
            const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
            auto area = bounds.withSizeKeepingCentre (size, size);
            const float r = size * 0.5f;
            const auto c = area.getCentre();
            const float stroke = juce::jmax (2.5f, r * 0.075f);
            const float arcR = r - stroke;
            const float angle = startA + pos * (endA - startA);
            const bool hover = s.isMouseOverOrDragging();

            // disco interno
            const float innerR = arcR - stroke * 2.2f;
            juce::ColourGradient grad (panel.brighter (0.10f), c.x, c.y - innerR,
                                       dark.darker (0.2f), c.x, c.y + innerR, false);
            g.setGradientFill (grad);
            g.fillEllipse (c.x - innerR, c.y - innerR, innerR * 2, innerR * 2);
            g.setColour (cream.withAlpha (0.07f));
            g.drawEllipse (c.x - innerR, c.y - innerR, innerR * 2, innerR * 2, 1.0f);

            // trilho
            juce::Path trackPath;
            trackPath.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startA, endA, true);
            g.setColour (track);
            g.strokePath (trackPath, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            // Origem do arco: knobs bipolares (faixa que passa pelo zero, ex.: ganho -18..+18,
            // pan) desenham a partir do 0; os demais, a partir do minimo. Automatico pela faixa.
            float originPos = 0.0f;
            const auto origin = s.getProperties()["mnArcOrigin"];
            if (! origin.isVoid())
                originPos = (float) s.valueToProportionOfLength ((double) origin);
            else if (s.getMinimum() < 0.0 && s.getMaximum() > 0.0)
                originPos = (float) s.valueToProportionOfLength (0.0);
            const float originA = startA + originPos * (endA - startA);

            // marca discreta na origem (so em knob bipolar)
            if (originPos > 0.001f)
            {
                const auto t1 = c.getPointOnCircumference (arcR - stroke * 1.1f, originA);
                const auto t2 = c.getPointOnCircumference (arcR + stroke * 1.1f, originA);
                g.setColour (cream.withAlpha (0.35f));
                g.drawLine ({ t1, t2 }, 1.2f);
            }

            // arco de valor + brilho
            if (std::abs (pos - originPos) > 0.001f)
            {
                juce::Path valuePath;
                valuePath.addCentredArc (c.x, c.y, arcR, arcR, 0.0f,
                                         juce::jmin (originA, angle), juce::jmax (originA, angle), true);
                g.setColour (gold.withAlpha (hover ? 0.22f : 0.14f));
                g.strokePath (valuePath, juce::PathStrokeType (stroke * 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour (gold);
                g.strokePath (valuePath, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }

            // ponto indicador
            const auto dot = c.getPointOnCircumference (arcR, angle);
            const float dotR = stroke * 0.95f;
            g.setColour (cream);
            g.fillEllipse (dot.x - dotR, dot.y - dotR, dotR * 2, dotR * 2);

            // traco do ponteiro no disco
            const auto p1 = c.getPointOnCircumference (innerR * 0.45f, angle);
            const auto p2 = c.getPointOnCircumference (innerR * 0.85f, angle);
            g.setColour (gold.withAlpha (0.9f));
            g.drawLine ({ p1, p2 }, juce::jmax (1.5f, stroke * 0.5f));

            // valor no centro
            g.setColour (cream.withAlpha (hover ? 1.0f : 0.85f));
            g.setFont (bodySemi (juce::jlimit (10.0f, 15.0f, innerR * 0.36f)));
            g.drawFittedText (s.getTextFromValue (s.getValue()),
                              juce::Rectangle<float> (c.x - innerR * 0.9f, c.y + innerR * 0.05f, innerR * 1.8f, innerR * 0.6f).toNearestInt(),
                              juce::Justification::centredTop, 1);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                   bool over, bool down) override
        {
            using namespace colours;
            auto r = b.getLocalBounds().toFloat().reduced (1.0f);
            const float corner = 7.0f;

            if (b.getToggleState())
            {
                g.setColour (gold.withAlpha (0.18f));
                g.fillRoundedRectangle (r.expanded (1.0f), corner + 1.0f);
                g.setColour (gold);
                g.fillRoundedRectangle (r, corner);
            }
            else
            {
                g.setColour (over || down ? gold.withAlpha (down ? 0.18f : 0.10f) : panel);
                g.fillRoundedRectangle (r, corner);
                g.setColour (over ? gold.withAlpha (0.7f) : line);
                g.drawRoundedRectangle (r, corner, 1.0f);
            }
        }

        juce::Font getTextButtonFont (juce::TextButton&, int h) override
        {
            return bodySemi (juce::jmin (14.0f, h * 0.38f)).withExtraKerningFactor (0.06f);
        }

        // Interruptor tipo "pill" para ToggleButton
        void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
        {
            using namespace colours;
            auto r = b.getLocalBounds().toFloat();
            const float h = juce::jmin (22.0f, r.getHeight() - 4.0f);
            auto pill = juce::Rectangle<float> (r.getX() + 2.0f, r.getCentreY() - h * 0.5f, h * 1.9f, h);
            const bool on = b.getToggleState();

            g.setColour (on ? gold : track);
            g.fillRoundedRectangle (pill, h * 0.5f);
            if (over)
            {
                g.setColour (cream.withAlpha (0.25f));
                g.drawRoundedRectangle (pill, h * 0.5f, 1.0f);
            }
            const float knobD = h - 6.0f;
            const float kx = on ? pill.getRight() - knobD - 3.0f : pill.getX() + 3.0f;
            g.setColour (on ? dark : cream.withAlpha (0.8f));
            g.fillEllipse (kx, pill.getY() + 3.0f, knobD, knobD);

            g.setColour (cream.withAlpha (on ? 1.0f : 0.7f));
            g.setFont (bodySemi (12.5f).withExtraKerningFactor (0.06f));
            g.drawText (b.getButtonText(), r.withLeft (pill.getRight() + 10.0f), juce::Justification::centredLeft);
        }

        juce::Font getComboBoxFont (juce::ComboBox&) override { return bodySemi (14.0f); }
        juce::Font getPopupMenuFont() override               { return body (14.0f); }
        juce::Font getLabelFont (juce::Label& l) override     { return l.getFont(); }

        void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
        {
            using namespace colours;
            auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
            g.setColour (panel);
            g.fillRoundedRectangle (r, 7.0f);
            g.setColour (box.isMouseOver() ? gold.withAlpha (0.7f) : line);
            g.drawRoundedRectangle (r, 7.0f, 1.0f);

            juce::Path arrow;
            const float ax = (float) w - 20.0f, ay = h * 0.5f;
            arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
            arrow.lineTo (ax, ay + 2.5f);
            arrow.lineTo (ax + 4.0f, ay - 2.0f);
            g.setColour (gold);
            g.strokePath (arrow, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    };

    // -------------------------------------------------------------------------
    // Desenho de cabecalho, paineis e rotulos
    inline void drawBackground (juce::Graphics& g, juce::Rectangle<int> b)
    {
        using namespace colours;
        juce::ColourGradient bg (dark.brighter (0.05f), 0.0f, 0.0f, dark.darker (0.25f), 0.0f, (float) b.getHeight(), false);
        g.setGradientFill (bg);
        g.fillRect (b);
    }

    inline void drawHeader (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& pluginName,
                            const juce::String& version)
    {
        using namespace colours;
        auto r = area.reduced (28, 0);

        g.setColour (gold);
        g.setFont (title (36.0f).withExtraKerningFactor (0.04f));
        g.drawText (pluginName, r.withTrimmedBottom (18), juce::Justification::bottomLeft);

        g.setColour (cream.withAlpha (0.55f));
        g.setFont (bodySemi (10.5f).withExtraKerningFactor (0.22f));
        g.drawText (juce::String (juce::CharPointer_UTF8 ("MEIA NOITE PRODU\xc3\x87\xc3\x95" "ES")),
                    r.withTop (r.getBottom() - 18), juce::Justification::topLeft);

        g.setColour (cream.withAlpha (0.4f));
        g.setFont (body (11.0f).withExtraKerningFactor (0.1f));
        g.drawText (version, r.withTrimmedBottom (20), juce::Justification::bottomRight);

        // linha fina com degrade nas pontas
        const float y = (float) area.getBottom() + 10.0f;
        juce::ColourGradient lg (gold.withAlpha (0.0f), (float) area.getX() + 28, y,
                                 gold.withAlpha (0.0f), (float) area.getRight() - 28, y, false);
        lg.addColour (0.15, gold.withAlpha (0.45f));
        lg.addColour (0.85, gold.withAlpha (0.45f));
        g.setGradientFill (lg);
        g.fillRect (juce::Rectangle<float> ((float) area.getX() + 28, y, (float) area.getWidth() - 56, 1.0f));
    }

    inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r)
    {
        using namespace colours;
        g.setColour (panel.withAlpha (0.85f));
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (cream.withAlpha (0.06f));
        g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
    }

    inline void drawCaption (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text,
                             juce::Justification j = juce::Justification::centred)
    {
        g.setColour (colours::cream.withAlpha (0.6f));
        g.setFont (bodySemi (10.5f).withExtraKerningFactor (0.2f));
        g.drawText (text, r, j);
    }

    // Knob padrao da colecao (sem caixa de texto: o valor aparece no centro)
    // REGRA DO ARCO: o arco sai de onde o parametro "nao faz nada".
    //  - faixa que passa pelo zero (ganho em dB, pan) -> arco sai do 0, automatico
    //  - faixa so positiva (freq, Q, mix, attack) -> arco sai do minimo, automatico
    //  - outro ponto neutro (ex.: ratio 1:1, pitch 1.0x) -> chame setArcOrigin
    inline void setArcOrigin (juce::Slider& s, double neutralValue)
    {
        s.getProperties().set ("mnArcOrigin", neutralValue);
        s.repaint();
    }

    inline void setupKnob (juce::Slider& s)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        s.setVelocityBasedMode (false);
        s.setMouseDragSensitivity (220);
        s.setPopupDisplayEnabled (false, false, nullptr);
    }
}
