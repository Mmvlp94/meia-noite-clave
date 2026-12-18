#include "PluginEditor.h"
#include "MusicTheory.h"

using namespace mn::colours;

namespace
{
    juce::String u8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }

    juce::String keyName (int t, bool isMinor) // ex.: "La menor"
    {
        return u8 (mt::namePtK (t, mt::keyUsesFlats (t, isMinor))) + (isMinor ? " menor" : " maior");
    }

    juce::String cifra (int t, bool isMinor) { return juce::String (mt::nameLetterK (t, mt::keyUsesFlats (t, isMinor))) + (isMinor ? "m" : ""); }

    // grafia da nota pelo grau: b -> bemol, # -> sustenido, natural -> armadura do tom
    juce::String spell (int tonic, bool isMinor, int iv, const juce::String& degree)
    {
        const int pc = tonic + iv;
        if (degree.startsWithChar ('b')) return u8 (mt::namePtFlat (pc));
        if (degree.startsWithChar ('#')) return u8 (mt::namePt (pc));
        return u8 (mt::namePtK (pc, mt::keyUsesFlats (tonic, isMinor)));
    }

    // Escalas para improvisar, relativas ao modo detectado
    struct ScaleDef { const char* nameMaj; const char* nameMin; std::array<int, 12> maj, min; };
    const ScaleDef& scaleDef (int idx)
    {
        static const ScaleDef defs[6] = {
            { "maior natural", "menor natural",            { 1,0,1,0,1,1,0,1,0,1,0,1 }, { 1,0,1,1,0,1,0,1,1,0,1,0 } },
            { "maior pentat\xc3\xb4nica", "menor pentat\xc3\xb4nica", { 1,0,1,0,1,0,0,1,0,1,0,0 }, { 1,0,0,1,0,1,0,1,0,0,1,0 } },
            { "blues maior", "blues menor",                { 1,0,1,1,1,0,0,1,0,1,0,0 }, { 1,0,0,1,0,1,1,1,0,0,1,0 } },
            { "maior harm\xc3\xb4nica", "menor harm\xc3\xb4nica", { 1,0,1,0,1,1,0,1,1,0,0,1 }, { 1,0,1,1,0,1,0,1,1,0,0,1 } },
            { "mixol\xc3\xad" "dio", "d\xc3\xb3rico",      { 1,0,1,0,1,1,0,1,0,1,1,0 }, { 1,0,1,1,0,1,0,1,0,1,1,0 } },
            { "l\xc3\xad" "dio", "fr\xc3\xadgio",          { 1,0,1,0,1,0,1,1,0,1,0,1 }, { 1,1,0,1,0,1,0,1,1,0,1,0 } },
        };
        return defs[juce::jlimit (0, 5, idx)];
    }

    juce::String degreeLabel (int iv, bool blues)
    {
        static const char* d[12] = { "1", "b2", "2", "b3", "3", "4", "#4", "5", "b6", "6", "b7", "7" };
        if (iv == 6 && blues) return "b5";
        return d[iv];
    }
}

ClaveEditor::ClaveEditor (ClaveProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);

    memoryBox.addItemList ({ "Curta (5 s)", u8 ("M\xc3\xa9" "dia (15 s)"), "Longa (60 s)" }, 1);
    scaleBox.addItemList ({ "Natural", u8 ("Pentat\xc3\xb4nica"), "Blues", u8 ("Harm\xc3\xb4nica"),
                            u8 ("D\xc3\xb3rico / Mixol\xc3\xad" "dio"), u8 ("Fr\xc3\xadgio / L\xc3\xad" "dio") }, 1);
    for (auto* c : { &memoryBox, &scaleBox })
    {
        c->setJustificationType (juce::Justification::centred);
        addAndMakeVisible (*c);
    }
    memoryAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "memory", memoryBox);
    scaleAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "scale", scaleBox);

    addAndMakeVisible (holdButton);
    holdAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "hold", holdButton);

    addAndMakeVisible (resetButton);
    resetButton.onClick = [this] { proc.analyzer.resetRequest = true; };

    setSize (940, 600);
    startTimerHz (20);
}

ClaveEditor::~ClaveEditor()
{
    setLookAndFeel (nullptr);
}

void ClaveEditor::timerCallback()
{
    auto& a = proc.analyzer;
    tonic = a.tonic.load(); minor = a.minor.load();
    altTonic = a.altTonic.load(); altMinor = a.altMinor.load();
    confidence += 0.2f * (a.confidence.load() - confidence);
    tuning = a.tuningCents.load();
    activity += 0.3f * (a.activity.load() - activity);
    for (int i = 0; i < 12; ++i)
        chroma[(size_t) i] += 0.3f * (a.chroma[(size_t) i].load() - chroma[(size_t) i]);
    repaint();
}

void ClaveEditor::paint (juce::Graphics& g)
{
    mn::drawBackground (g, getLocalBounds());
    mn::drawHeader (g, getLocalBounds().removeFromTop (78), "MEIA NOITE CLAVE", "v1.0");
    paintKeyPanel (g, keyPanel);
    paintSidePanel (g, sidePanel);
    paintNotesPanel (g, notesPanel);
}

// ------------------------------------------------------------------ tom detectado
void ClaveEditor::paintKeyPanel (juce::Graphics& g, juce::Rectangle<int> area)
{
    mn::drawPanel (g, area.toFloat());
    auto r = area.reduced (24, 16);
    const bool held = proc.apvts.getRawParameterValue ("hold")->load() > 0.5f;

    auto top = r.removeFromTop (18);
    mn::drawCaption (g, top, "TOM DETECTADO", juce::Justification::centredLeft);
    {
        const juce::String st = held ? "TRAVADO" : (activity > 0.05f ? "OUVINDO" : u8 ("SIL\xc3\x8aNCIO"));
        g.setColour (held ? cream.withAlpha (0.8f) : (activity > 0.05f ? gold : cream.withAlpha (0.4f)));
        g.setFont (mn::bodySemi (10.5f).withExtraKerningFactor (0.2f));
        g.drawText (st, top.withTrimmedRight (16), juce::Justification::centredRight);
        const float d = 7.f;
        auto dot = juce::Rectangle<float> ((float) top.getRight() - d, top.getCentreY() - d * 0.5f, d, d);
        g.setColour (activity > 0.05f && ! held ? gold.withAlpha (0.4f + 0.6f * juce::jlimit (0.f, 1.f, activity)) : cream.withAlpha (0.25f));
        g.fillEllipse (dot);
    }

    auto big = r.removeFromTop (104);
    auto sub = r.removeFromTop (22);
    r.removeFromTop (6);
    auto alt = r.removeFromTop (18);

    if (tonic >= 0)
    {
        const auto name = keyName (tonic, minor).toUpperCase();
        g.setColour (gold);
        g.setFont (mn::title (96.f).withExtraKerningFactor (0.02f));
        g.drawText (name, big.withTrimmedTop (6), juce::Justification::centredLeft);

        // cifra + confianca
        g.setColour (cream.withAlpha (0.85f));
        g.setFont (mn::bodySemi (15.f));
        const auto cf = cifra (tonic, minor);
        g.drawText (cf, sub, juce::Justification::centredLeft);
        const float cfW = juce::GlyphArrangement::getStringWidth (mn::bodySemi (15.f), cf);

        const juce::String lvl = confidence > 0.7f ? "ALTA" : (confidence > 0.4f ? u8 ("M\xc3\x89" "DIA") : "BAIXA");
        auto confArea = sub.withTrimmedLeft ((int) cfW + 18);
        g.setColour (cream.withAlpha (0.55f));
        g.setFont (mn::bodySemi (10.5f).withExtraKerningFactor (0.2f));
        g.drawText (u8 ("CONFIAN\xc3\x87" "A"), confArea.removeFromLeft (84), juce::Justification::centredLeft);
        auto bar = confArea.removeFromLeft (120).toFloat().withSizeKeepingCentre (120.f, 5.f);
        g.setColour (track);
        g.fillRoundedRectangle (bar, 2.5f);
        g.setColour (gold);
        g.fillRoundedRectangle (bar.withWidth (juce::jmax (5.f, bar.getWidth() * confidence)), 2.5f);
        g.setColour (cream.withAlpha (0.8f));
        g.drawText (lvl, confArea.withTrimmedLeft (10), juce::Justification::centredLeft);

        // relativo e segunda opcao
        const int rel = minor ? mt::wrap12 (tonic + 3) : mt::wrap12 (tonic + 9);
        juce::String t = u8 ("Relativo: ") + keyName (rel, ! minor) + u8 (" (mesmas notas)");
        const bool altIsRel = altTonic == rel && altMinor != minor;
        if (altTonic >= 0 && ! altIsRel)
            t += u8 ("   \xc2\xb7   Segunda op\xc3\xa7\xc3\xa3o: ") + keyName (altTonic, altMinor);
        g.setColour (cream.withAlpha (0.6f));
        g.setFont (mn::body (12.5f));
        g.drawText (t, alt, juce::Justification::centredLeft);
    }
    else
    {
        g.setColour (cream.withAlpha (0.18f));
        g.setFont (mn::title (96.f));
        g.drawText (u8 ("\xe2\x80\x94"), big.withTrimmedTop (6), juce::Justification::centredLeft);
        g.setColour (cream.withAlpha (0.6f));
        g.setFont (mn::body (13.f));
        g.drawText (u8 ("Toque a m\xc3\xbasica: precisa de harmonia (acordes, baixo, melodia)."), sub, juce::Justification::centredLeft);
    }

    // cromagrama
    r.removeFromTop (12);
    auto chart = r;
    auto labels = chart.removeFromBottom (16);
    const float cw = chart.getWidth() / 12.f;
    const auto& natural = minor ? scaleDef (0).min : scaleDef (0).maj;
    for (int i = 0; i < 12; ++i)
    {
        auto col = juce::Rectangle<float> (chart.getX() + i * cw, (float) chart.getY(), cw, (float) chart.getHeight()).reduced (5.f, 0);
        g.setColour (track.withAlpha (0.6f));
        g.fillRoundedRectangle (col, 3.f);
        const bool inKey = tonic >= 0 && natural[(size_t) mt::wrap12 (i - tonic)] != 0;
        const float h = col.getHeight() * juce::jlimit (0.f, 1.f, chroma[(size_t) i]);
        auto fill = col.removeFromBottom (juce::jmax (2.f, h));
        g.setColour (tonic < 0 ? cream.withAlpha (0.35f) : (inKey ? gold : cream.withAlpha (0.22f)));
        g.fillRoundedRectangle (fill, 3.f);
        g.setColour (i == tonic ? gold : cream.withAlpha (inKey || tonic < 0 ? 0.75f : 0.35f));
        g.setFont (i == tonic ? mn::bodySemi (11.f) : mn::body (11.f));
        g.drawText (u8 (mt::namePtK (i, tonic >= 0 && mt::keyUsesFlats (tonic, minor))), juce::Rectangle<float> (chart.getX() + i * cw, (float) labels.getY() + 2, cw, 14.f), juce::Justification::centred);
    }
}

// ------------------------------------------------------------------ controles
void ClaveEditor::paintSidePanel (juce::Graphics& g, juce::Rectangle<int> area)
{
    mn::drawPanel (g, area.toFloat());
    auto r = area.reduced (20, 16);
    mn::drawCaption (g, r.removeFromTop (18), u8 ("AN\xc3\x81LISE"), juce::Justification::centredLeft);
    mn::drawCaption (g, memoryCaption, u8 ("MEM\xc3\x93RIA"), juce::Justification::centredLeft);

    // dica
    {
        auto hint = area.reduced (20, 16);
        hint.removeFromTop (138);
        hint = hint.removeFromTop (40);
        g.setColour (cream.withAlpha (0.45f));
        g.setFont (mn::body (11.5f));
        g.drawFittedText (u8 ("Longa para a m\xc3\xbasica inteira; curta para trechos que mudam de tom. Travar segura o resultado."),
                          hint, juce::Justification::topLeft, 3);
    }

    // afinacao
    auto tun = area.reduced (20, 16).removeFromBottom (58);
    g.setColour (cream.withAlpha (0.6f));
    g.setFont (mn::bodySemi (10.5f).withExtraKerningFactor (0.2f));
    g.drawText (u8 ("AFINA\xc3\x87\xc3\x83O DA M\xc3\x9aSICA"), tun.removeFromTop (16), juce::Justification::centredLeft);
    const int c = juce::roundToInt (tuning);
    const double a4 = 440.0 * std::pow (2.0, tuning / 1200.0);
    g.setColour (cream.withAlpha (0.9f));
    g.setFont (mn::bodySemi (15.f));
    g.drawText ((c > 0 ? "+" : (c < 0 ? u8 ("\xe2\x88\x92") : juce::String())) + juce::String (std::abs (c)) + " cents",
                tun.removeFromTop (22), juce::Justification::centredLeft);
    g.setColour (cream.withAlpha (0.5f));
    g.setFont (mn::body (11.5f));
    g.drawText (u8 ("L\xc3\xa1 = ") + juce::String (a4, 1).replace (".", ",") + " Hz" + (std::abs (c) > 10 ? u8 (" \xc2\xb7 afine o instrumento") : juce::String()),
                tun.removeFromTop (16), juce::Justification::centredLeft);
}

// ------------------------------------------------------------------ notas para improvisar
void ClaveEditor::paintKeyboard (juce::Graphics& g, juce::Rectangle<float> r, int t,
                                 const std::array<int, 12>& mask, const std::array<int, 12>& rest)
{
    const int whitePcs[7] = { 0, 2, 4, 5, 7, 9, 11 };
    const int blackPcs[5] = { 1, 3, 6, 8, 10 };
    const float blackPos[5] = { 1, 2, 4, 5, 6 };
    const float ww = r.getWidth() / 14.f;

    auto allowed = [&] (int pc) { return t >= 0 && mask[(size_t) mt::wrap12 (pc - t)] != 0; };
    auto isRest  = [&] (int pc) { return t >= 0 && rest[(size_t) mt::wrap12 (pc - t)] != 0; };

    auto mark = [&] (juce::Rectangle<float> key, int pc, bool black)
    {
        if (! allowed (pc)) return;
        const float d = isRest (pc) ? 12.f : 8.f;
        const auto c = juce::Point<float> (key.getCentreX(), key.getBottom() - (black ? 11.f : 13.f));
        g.setColour (gold);
        if (pc == t)
        {
            g.fillEllipse (c.x - d * 0.5f, c.y - d * 0.5f, d, d);
            g.setColour (gold.withAlpha (0.35f));
            g.drawEllipse (c.x - d * 0.5f - 3.f, c.y - d * 0.5f - 3.f, d + 6.f, d + 6.f, 1.5f);
        }
        else if (isRest (pc))
            g.drawEllipse (c.x - d * 0.5f, c.y - d * 0.5f, d, d, 2.2f);
        else
            g.fillEllipse (c.x - d * 0.5f, c.y - d * 0.5f, d, d);
    };

    for (int o = 0; o < 2; ++o)
        for (int i = 0; i < 7; ++i)
        {
            const int pc = whitePcs[i];
            auto key = juce::Rectangle<float> (r.getX() + (o * 7 + i) * ww, r.getY(), ww, r.getHeight()).reduced (1.5f, 0);
            g.setColour (allowed (pc) ? cream : cream.withAlpha (0.45f));
            g.fillRoundedRectangle (key, 4.f);
            mark (key, pc, false);
        }
    for (int o = 0; o < 2; ++o)
        for (int i = 0; i < 5; ++i)
        {
            const int pc = blackPcs[i];
            const float bw = ww * 0.62f;
            auto key = juce::Rectangle<float> (r.getX() + (o * 7 + blackPos[i]) * ww - bw * 0.5f, r.getY(), bw, r.getHeight() * 0.6f);
            g.setColour (dark);
            g.fillRoundedRectangle (key.expanded (1.5f, 0), 4.f);
            g.setColour (allowed (pc) ? panel.brighter (0.35f) : panel.brighter (0.08f));
            g.fillRoundedRectangle (key, 3.f);
            mark (key, pc, true);
        }
}

void ClaveEditor::paintNotesPanel (juce::Graphics& g, juce::Rectangle<int> area)
{
    mn::drawPanel (g, area.toFloat());
    auto r = area.reduced (24, 16);
    mn::drawCaption (g, r.removeFromTop (18), "NOTAS PARA IMPROVISAR", juce::Justification::centredLeft);
    r.removeFromTop (12);

    const int scaleIdx = (int) proc.apvts.getRawParameterValue ("scale")->load();
    const auto& def = scaleDef (scaleIdx);
    const auto& mask = minor ? def.min : def.maj;
    std::array<int, 12> rest {}; // notas do acorde do tom (1, 3, 5): repouso
    rest[0] = 1; rest[(size_t) (minor ? 3 : 4)] = 1; rest[7] = 1;

    auto kb = r.removeFromLeft (448).toFloat();
    paintKeyboard (g, kb, tonic, mask, rest);
    r.removeFromLeft (28);

    if (tonic < 0)
    {
        g.setColour (cream.withAlpha (0.5f));
        g.setFont (mn::body (13.f));
        g.drawFittedText (u8 ("Assim que o tom aparecer, as notas permitidas acendem no teclado."), r, juce::Justification::centredLeft, 3);
        return;
    }

    // nome da escala
    auto title = r.removeFromTop (26);
    g.setColour (gold);
    g.setFont (mn::title (24.f).withExtraKerningFactor (0.04f));
    g.drawText ((u8 (mt::namePtK (tonic, mt::keyUsesFlats (tonic, minor))) + " " + u8 (minor ? def.nameMin : def.nameMaj)).toUpperCase(), title, juce::Justification::centredLeft);
    r.removeFromTop (8);

    // lista de notas com o grau embaixo
    juce::Array<int> ivs;
    for (int i = 0; i < 12; ++i) if (mask[(size_t) i]) ivs.add (i);
    auto row = r.removeFromTop (46);
    const float cell = juce::jmin (52.f, row.getWidth() / (float) juce::jmax (1, ivs.size()));
    for (int k = 0; k < ivs.size(); ++k)
    {
        const int iv = ivs[k];
        auto c = juce::Rectangle<float> (row.getX() + k * cell, (float) row.getY(), cell, (float) row.getHeight());
        const bool isR = rest[(size_t) iv] != 0;
        g.setColour (isR ? gold : cream.withAlpha (0.92f));
        g.setFont (mn::title (24.f));
        g.drawText (spell (tonic, minor, iv, degreeLabel (iv, scaleIdx == 2)).toUpperCase(), c.removeFromTop (26), juce::Justification::centredLeft);
        g.setColour (cream.withAlpha (0.45f));
        g.setFont (mn::body (11.f));
        g.drawText (degreeLabel (iv, scaleIdx == 2), c, juce::Justification::topLeft);
    }

    r.removeFromTop (6);
    juce::StringArray restNames;
    for (int iv : { 0, minor ? 3 : 4, 7 }) restNames.add (spell (tonic, minor, iv, degreeLabel (iv, false)));
    g.setColour (cream.withAlpha (0.65f));
    g.setFont (mn::body (12.f));
    g.drawFittedText (u8 ("Repouso (acorde de ") + cifra (tonic, minor) + "): " + restNames.joinIntoString (", ")
                      + u8 (". Termine as frases nelas."), r.removeFromTop (34), juce::Justification::topLeft, 2);
}

void ClaveEditor::resized()
{
    auto r = getLocalBounds().reduced (28, 0);
    r.removeFromTop (102);
    r.removeFromBottom (24);

    auto topRow = r.removeFromTop (272);
    keyPanel = topRow.removeFromLeft (586);
    topRow.removeFromLeft (14);
    sidePanel = topRow;
    r.removeFromTop (14);
    notesPanel = r;

    auto s = sidePanel.reduced (20, 16);
    s.removeFromTop (30);
    memoryCaption = s.removeFromTop (16);
    memoryBox.setBounds (s.removeFromTop (34));
    s.removeFromTop (14);
    auto row = s.removeFromTop (34);
    holdButton.setBounds (row.removeFromLeft (row.getWidth() / 2));
    resetButton.setBounds (row.reduced (4, 0));

    // combo da escala no canto do painel de notas
    auto n = notesPanel.reduced (24, 12);
    scaleBox.setBounds (n.removeFromTop (30).removeFromRight (210));
}
