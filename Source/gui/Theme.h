// Unity Blind Pro - Peace Audio Labs
// Colores, letras y piezas de dibujo del diseno aprobado (opcion B, version 2).
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"
#include "Lang.h"

namespace ub::theme
{
inline const juce::Colour bg       { 0xff0a0f14 };
inline const juce::Colour glow     { 0xff11232b };
inline const juce::Colour panel    { 0xff0e151c };
inline const juce::Colour panelAlt { 0xff0c1319 };
inline const juce::Colour well     { 0xff0a1016 };
inline const juce::Colour border   { 0xff1b2630 };
inline const juce::Colour line     { 0xff26333e };
inline const juce::Colour rowLine  { 0xff141e27 };
inline const juce::Colour selRow   { 0xff0f2128 };
inline const juce::Colour selFill  { 0xff14323a };
inline const juce::Colour selEdge  { 0xff1f5b57 };
inline const juce::Colour cyan     { 0xff2fd4c8 };
inline const juce::Colour blue     { 0xff22b8f0 };
inline const juce::Colour teal2    { 0xff1e4a50 };
inline const juce::Colour orange   { 0xfff08a3c };
inline const juce::Colour orangeLt { 0xfff5b26b };
inline const juce::Colour green    { 0xff7fd18b };
inline const juce::Colour text     { 0xffe4ecf1 };
inline const juce::Colour bright   { 0xfff4f8fa };
inline const juce::Colour soft     { 0xffc9d4db };
inline const juce::Colour muted    { 0xff8fa2af };
inline const juce::Colour dim      { 0xff6e808c };
inline const juce::Colour faint    { 0xff5c6e7a };
inline const juce::Colour star     { 0xff4e8e8a };

inline juce::Colour trackColour (int i)
{
    static const juce::uint32 c[] = { 0xffe8935a, 0xff7fbf6a, 0xff3aa8f0, 0xffa98be8, 0xffe8c25a,
                                      0xff2fd4c8, 0xffe86a8a, 0xff9ad04a, 0xff5a8ce8, 0xffd08ae8 };
    return juce::Colour (c[(size_t) (i % 10)]);
}

struct Fonts
{
    juce::Typeface::Ptr inter, interSemi, barlow, barlowSemi, barlowLight, mono, script;
    static Fonts& get() { static Fonts f; return f; }

    juce::Font ui (float h, bool strong = false) const { return juce::Font (juce::FontOptions (strong ? interSemi : inter).withHeight (h)); }
    juce::Font brand (float h) const                   { return juce::Font (juce::FontOptions (barlowSemi).withHeight (h)); }
    juce::Font brandLight (float h) const              { return juce::Font (juce::FontOptions (barlowLight).withHeight (h)); }
    juce::Font number (float h) const                  { return juce::Font (juce::FontOptions (barlowLight).withHeight (h)); }
    juce::Font signature (float h) const               { return juce::Font (juce::FontOptions (script).withHeight (h)); }

private:
    Fonts()
    {
        auto load = [] (const void* d, int n) { return juce::Typeface::createSystemTypefaceFor (d, (size_t) n); };
        inter       = load (BinaryData::InterMedium_ttf, BinaryData::InterMedium_ttfSize);
        interSemi   = load (BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize);
        barlow      = load (BinaryData::BarlowRegular_ttf, BinaryData::BarlowRegular_ttfSize);
        barlowSemi  = load (BinaryData::BarlowSemiBold_ttf, BinaryData::BarlowSemiBold_ttfSize);
        barlowLight = load (BinaryData::BarlowRegular_ttf, BinaryData::BarlowRegular_ttfSize);
        mono        = load (BinaryData::JetBrainsMono_ttf, BinaryData::JetBrainsMono_ttfSize);
        script      = load (BinaryData::AlluraRegular_ttf, BinaryData::AlluraRegular_ttfSize);
    }
};

/** Texto con espaciado entre letras (etiquetas del diseno). */
inline void spaced (juce::Graphics& g, const juce::String& sIn, juce::Rectangle<float> area, const juce::Font& font,
                    float tracking, juce::Colour c, juce::Justification just = juce::Justification::centredLeft)
{
    const juce::String s = ub::tr (sIn);   // idioma (1.0.3)
    juce::GlyphArrangement ga;
    ga.addLineOfText (font, s, 0.0f, 0.0f);
    for (int i = 0; i < ga.getNumGlyphs(); ++i) ga.getGlyph (i).moveBy (tracking * (float) i, 0.0f);
    auto b = ga.getBoundingBox (0, -1, true);
    float x = area.getX();
    if (just.testFlags (juce::Justification::horizontallyCentred)) x = area.getCentreX() - b.getWidth() * 0.5f;
    else if (just.testFlags (juce::Justification::right)) x = area.getRight() - b.getWidth();
    const float y = area.getCentreY() + (font.getAscent() - font.getDescent()) * 0.5f;
    ga.moveRangeOfGlyphs (0, -1, x - b.getX(), y);
    g.setColour (c);
    ga.draw (g);
}

inline void label (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, juce::Colour c = muted,
                   juce::Justification j = juce::Justification::centredLeft)
{
    spaced (g, s, r, Fonts::get().ui (11.0f, true), 2.0f, c, j);
}

inline void txt (juce::Graphics& g, const juce::String& sIn, juce::Rectangle<float> r, float size, juce::Colour c,
                 juce::Justification j = juce::Justification::centredLeft, bool strong = false)
{
    const juce::String s = ub::tr (sIn);   // idioma (1.0.3)
    g.setColour (c);
    g.setFont (Fonts::get().ui (size, strong));
    // texto que no cabe en una linea y caja alta: varias lineas
    if (r.getHeight() >= size * 2.4f && juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), s) > r.getWidth())
        g.drawFittedText (s, r.toNearestInt(), j.getOnlyHorizontalFlags() | juce::Justification::top, juce::jmax (2, (int) (r.getHeight() / (size * 1.35f))), 1.0f);
    else
        g.drawText (s, r, j, true);
}

// ---------------------------------------------------------------- relieve (aspecto 3D)
inline const juce::Colour panelTop { 0xff131e27 };
inline const juce::Colour panelBot { 0xff0b1218 };

/** Panel con sombra, degradado vertical y brillo en el borde superior (como los modulos de Unity Vocal Pro). */
inline void card (juce::Graphics& g, juce::Rectangle<float> r, float radius = 18.0f, juce::Colour edge = border)
{
    juce::Path p; p.addRoundedRectangle (r, radius);
    juce::DropShadow (juce::Colours::black.withAlpha (0.45f), 26, { 0, 12 }).drawForPath (g, p);
    g.setGradientFill (juce::ColourGradient (panelTop, 0, r.getY(), panelBot, 0, r.getBottom(), false));
    g.fillPath (p);
    g.setColour (edge);
    g.strokePath (p, juce::PathStrokeType (1.0f));
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.0f), r.getX() + radius, 0,
                                             juce::Colours::white.withAlpha (0.0f), r.getRight() - radius, 0, false));
    juce::ColourGradient hl (juce::Colours::white.withAlpha (0.0f), r.getX() + radius, r.getY(), juce::Colours::white.withAlpha (0.0f), r.getRight() - radius, r.getY(), false);
    hl.addColour (0.5, juce::Colours::white.withAlpha (0.10f));
    g.setGradientFill (hl);
    g.fillRect (r.getX() + radius, r.getY() + 0.5f, r.getWidth() - 2 * radius, 1.0f);
}

/** Hueco hundido (fondo de selectores y campos). */
inline void well3d (juce::Graphics& g, juce::Rectangle<float> r, float radius)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff070b0f), 0, r.getY(), juce::Colour (0xff0d151c), 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, radius);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (r.reduced (0.5f).translated (0, 0.5f), radius, 1.0f);
    g.setColour (juce::Colour (0xff22303b));
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

/** Tecla en relieve (oscura) con brillo arriba y sombra abajo. */
inline void key3d (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour top = juce::Colour (0xff1a2631), juce::Colour bot = juce::Colour (0xff0e161d))
{
    juce::Path p; p.addRoundedRectangle (r, radius);
    juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 8, { 0, 3 }).drawForPath (g, p);
    g.setGradientFill (juce::ColourGradient (top, 0, r.getY(), bot, 0, r.getBottom(), false));
    g.fillPath (p);
    g.setColour (juce::Colour (0xff2a3946)); g.strokePath (p, juce::PathStrokeType (1.0f));
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawLine (r.getX() + radius, r.getY() + 1.2f, r.getRight() - radius, r.getY() + 1.2f, 1.0f);
}

inline juce::ColourGradient brandGradient (juce::Rectangle<float> r)
{
    return juce::ColourGradient (blue, r.getX(), r.getY(), cyan, r.getRight(), r.getY(), false);
}

/** Boton con degradado azul -> menta (accion principal). */
inline void primary (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& s, float size = 14.0f)
{
    const float rad = r.getHeight() * 0.5f;
    juce::Path p; p.addRoundedRectangle (r, rad);
    juce::DropShadow (cyan.withAlpha (0.30f), 16, { 0, 4 }).drawForPath (g, p);
    juce::DropShadow (juce::Colours::black.withAlpha (0.5f), 6, { 0, 3 }).drawForPath (g, p);
    g.setGradientFill (brandGradient (r));
    g.fillPath (p);
    // brillo superior (vidrio) y borde inferior mas oscuro
    juce::Path top; top.addRoundedRectangle (r.reduced (2.0f, 1.5f).withHeight (r.getHeight() * 0.45f), rad * 0.8f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.35f), 0, r.getY(), juce::Colours::white.withAlpha (0.0f), 0, r.getY() + r.getHeight() * 0.5f, false));
    g.fillPath (top);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.strokePath (p, juce::PathStrokeType (1.0f));
    txt (g, s, r, size, juce::Colour (0xff06121a), juce::Justification::centred, true);
}

/** Pildora: seleccionada (fondo menta oscuro) o no. */
inline void pill (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& s, bool on, float size = 12.0f,
                  bool outlined = false, juce::Colour accent = cyan)
{
    const float rad = r.getHeight() * 0.5f;
    if (on)
    {
        juce::Path p; p.addRoundedRectangle (r, rad);
        juce::DropShadow (juce::Colours::black.withAlpha (0.5f), 5, { 0, 2 }).drawForPath (g, p);
        const juce::Colour base = accent == cyan ? selFill : accent.withAlpha (0.22f);
        g.setGradientFill (juce::ColourGradient (base.brighter (0.25f), 0, r.getY(), base.darker (0.3f), 0, r.getBottom(), false));
        g.fillPath (p);
        g.setColour (juce::Colours::white.withAlpha (0.09f));
        g.drawLine (r.getX() + rad, r.getY() + 1.0f, r.getRight() - rad, r.getY() + 1.0f, 1.0f);
    }
    if (outlined || on)
    {
        g.setColour (on ? (outlined ? accent : accent.withAlpha (0.0f)) : line);
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
    }
    txt (g, s, r, size, on ? (outlined ? text : accent) : muted, juce::Justification::centred);
}

inline void ghost (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& s, float size = 13.0f, juce::Colour c = muted)
{
    key3d (g, r, r.getHeight() * 0.5f);
    txt (g, s, r, size, c, juce::Justification::centred);
}

inline void dot (juce::Graphics& g, juce::Point<float> c, juce::Colour col, float rad = 4.0f)
{
    g.setColour (col.withAlpha (0.35f)); g.fillEllipse (c.x - rad * 2, c.y - rad * 2, rad * 4, rad * 4);
    g.setColour (col); g.fillEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2);
}

/** Logo: "UNITY" Barlow SemiBold blanco + "BLIND" Barlow Regular cian + recuadro "PRO". */
inline void logo (juce::Graphics& g, juce::Point<float> centreTop, float size)
{
    const auto& f = Fonts::get();
    auto arrange = [size] (const juce::Font& font, const juce::String& t, float trackEm)
    {
        juce::GlyphArrangement ga; ga.addLineOfText (font, t, 0, 0);
        for (int i = 0; i < ga.getNumGlyphs(); ++i) ga.getGlyph (i).moveBy (trackEm * size * (float) i, 0);
        return ga;
    };
    auto gu = arrange (f.brand (size), "UNITY", 0.27f);
    auto gb = arrange (f.brandLight (size), "BLIND", 0.27f);
    auto gp = arrange (f.brand (size * 0.47f), "PRO", 0.2f);
    const float wu = gu.getBoundingBox (0, -1, true).getRight() + 0.27f * size;
    const float wb = gb.getBoundingBox (0, -1, true).getRight();
    const float wp = gp.getBoundingBox (0, -1, true).getRight() + size * 0.5f;
    const float total = wu + wb + size * 0.45f + wp;
    const float x = centreTop.x - total * 0.5f, base = centreTop.y + size * 0.82f;
    gu.moveRangeOfGlyphs (0, -1, x, base); g.setColour (bright); gu.draw (g);
    gb.moveRangeOfGlyphs (0, -1, x + wu, base); g.setColour (cyan); gb.draw (g);
    const float px = x + wu + wb + size * 0.45f;
    juce::Rectangle<float> box (px, base - size * 0.52f, wp, size * 0.56f);
    g.setColour (cyan); g.drawRoundedRectangle (box, 5.0f, 1.5f);
    gp.moveRangeOfGlyphs (0, -1, px + size * 0.22f, base - size * 0.07f); g.setColour (text); gp.draw (g);
}

/** Pie como el de Unity Vocal Pro: PEACE AUDIO LABS a la izquierda, lema en el centro, UNITY BLIND PRO + version a la derecha. */
inline void footer (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& version)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0c131b), 0, r.getY(), juce::Colour (0xff0a1016), 0, r.getBottom(), false));
    g.fillRect (r);
    g.setColour (border); g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.0f);
    const auto nameFont = Fonts::get().brand (14.0f);
    const float base = r.getCentreY() + (nameFont.getAscent() - nameFont.getDescent()) * 0.5f - 1.0f;
    auto glyphs = [&] (const juce::String& t, const juce::Font& f, float track)
    {
        juce::GlyphArrangement ga; ga.addLineOfText (f, t, 0, 0);
        for (int i = 0; i < ga.getNumGlyphs(); ++i) ga.getGlyph (i).moveBy (track * (float) i, 0);
        return ga;
    };
    auto fillGrad = [&] (juce::GlyphArrangement& ga, float x, float b, float gx0, float gx1)
    {
        ga.moveRangeOfGlyphs (0, -1, x, b);
        juce::Path p; ga.createPath (p);
        g.setGradientFill (juce::ColourGradient (blue, gx0, 0, cyan, gx1, 0, false)); g.fillPath (p);
    };
    // izquierda
    {
        auto gp = glyphs ("PEACE", nameFont, 2.0f), ga = glyphs ("AUDIO LABS", nameFont, 2.0f);
        const float wp = gp.getBoundingBox (0, -1, true).getWidth(), wa = ga.getBoundingBox (0, -1, true).getWidth();
        const float x0 = r.getX() + 28;
        gp.moveRangeOfGlyphs (0, -1, x0, base); g.setColour (soft); gp.draw (g);
        fillGrad (ga, x0 + wp + 8, base, x0 + wp + 8, x0 + wp + 8 + wa);
    }
    // centro
    {
        const auto tf = Fonts::get().ui (11.0f, true);
        const juce::String parts[] = { ub::tr ("NIVEL IGUALADO"), ub::tr ("SIN COMPRESI\xc3\x93N"), ub::tr ("SIN LIMITACI\xc3\x93N") };
        juce::GlyphArrangement pg[3]; float pw[3], total = 0; const float sep = 26;
        for (int k = 0; k < 3; ++k) { pg[k] = glyphs (parts[k], tf, 2.4f); pw[k] = pg[k].getBoundingBox (0, -1, true).getWidth(); total += pw[k]; }
        total += 2 * sep;
        float x = r.getCentreX() - total * 0.5f; const float x0 = x, x1 = x + total;
        const float tb = r.getCentreY() + (tf.getAscent() - tf.getDescent()) * 0.5f - 1.0f;
        for (int k = 0; k < 3; ++k)
        {
            fillGrad (pg[k], x, tb, x0, x1);
            x += pw[k];
            if (k < 2)
            {
                const juce::Point<float> c (x + sep * 0.5f, r.getCentreY());
                for (int q = 3; q >= 1; --q) { g.setColour (cyan.withAlpha (0.10f * (float) (4 - q))); g.fillEllipse (juce::Rectangle<float> (3.0f + 2.0f * q, 3.0f + 2.0f * q).withCentre (c)); }
                g.setColour (cyan); g.fillEllipse (juce::Rectangle<float> (3.5f, 3.5f).withCentre (c));
                x += sep;
            }
        }
    }
    // derecha
    {
        juce::GlyphArrangement gv; gv.addLineOfText (Fonts::get().ui (11.5f), "v" + version, 0, 0);
        const float wv = gv.getBoundingBox (0, -1, true).getWidth();
        auto gu = glyphs ("UNITY", nameFont, 2.0f), gb = glyphs ("BLIND PRO", nameFont, 2.0f);
        const float wu = gu.getBoundingBox (0, -1, true).getWidth(), wb = gb.getBoundingBox (0, -1, true).getWidth();
        const float right = r.getRight() - 28;
        const float xv = right - wv, xb = xv - 10 - wb, xu = xb - 8 - wu;
        gu.moveRangeOfGlyphs (0, -1, xu, base); g.setColour (soft); gu.draw (g);
        fillGrad (gb, xb, base, xb, xb + wb);
        gv.moveRangeOfGlyphs (0, -1, xv, base); g.setColour (faint); gv.draw (g);
    }
}

inline juce::String fmtDb (double v, int decimals = 1)
{
    if (v <= -99.0) return "--";
    const juce::String s = juce::String (std::abs (v), decimals);
    return (v < -0.0499 ? juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")) : (v > 0.0499 ? juce::String ("+") : juce::String())) + s;
}

inline juce::String fmtTime (double sec)
{
    const int s = (int) std::floor (juce::jmax (0.0, sec));
    return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
}

// ---------------------------------------------------------------- iconos dibujados (no dependen de la letra)
inline void starShape (juce::Graphics& g, juce::Point<float> c, float r, bool filled, juce::Colour col)
{
    juce::Path p; p.addStar (c, 5, r * 0.45f, r, -juce::MathConstants<float>::halfPi * 0.0f);
    g.setColour (col);
    if (filled) g.fillPath (p); else g.strokePath (p, juce::PathStrokeType (1.0f));
}
inline void stars (juce::Graphics& g, juce::Rectangle<float> r, int n, juce::Colour col, float size = 7.0f, float gap = 17.0f)
{
    for (int i = 0; i < 5; ++i)
        starShape (g, { r.getX() + size + (float) i * gap, r.getCentreY() }, size, i < n, col);
}
inline void playIcon (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col, bool playing)
{
    g.setColour (col);
    const auto c = r.getCentre(); const float s = r.getHeight() * 0.22f;
    if (playing) { g.fillRect (c.x - s * 0.9f, c.y - s, s * 0.6f, s * 2); g.fillRect (c.x + s * 0.3f, c.y - s, s * 0.6f, s * 2); }
    else { juce::Path p; p.addTriangle (c.x - s * 0.7f, c.y - s, c.x - s * 0.7f, c.y + s, c.x + s * 1.1f, c.y); g.fillPath (p); }
}
inline void chevron (juce::Graphics& g, juce::Point<float> c, float s, bool right, juce::Colour col)
{
    juce::Path p; const float d = right ? 1.0f : -1.0f;
    p.startNewSubPath (c.x - d * s * 0.4f, c.y - s); p.lineTo (c.x + d * s * 0.4f, c.y); p.lineTo (c.x - d * s * 0.4f, c.y + s);
    g.setColour (col); g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
inline void check (juce::Graphics& g, juce::Point<float> c, float s, juce::Colour col)
{
    juce::Path p; p.startNewSubPath (c.x - s, c.y); p.lineTo (c.x - s * 0.3f, c.y + s * 0.7f); p.lineTo (c.x + s, c.y - s * 0.7f);
    g.setColour (col); g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
inline void heart (juce::Graphics& g, juce::Point<float> c, float s, bool filled, juce::Colour col)
{
    juce::Path p;
    p.startNewSubPath (c.x, c.y + s * 0.9f);
    p.cubicTo (c.x - s * 1.6f, c.y - s * 0.1f, c.x - s * 0.8f, c.y - s * 1.3f, c.x, c.y - s * 0.4f);
    p.cubicTo (c.x + s * 0.8f, c.y - s * 1.3f, c.x + s * 1.6f, c.y - s * 0.1f, c.x, c.y + s * 0.9f);
    p.closeSubPath();
    g.setColour (col);
    if (filled) g.fillPath (p); else g.strokePath (p, juce::PathStrokeType (1.3f));
}
inline void cross (juce::Graphics& g, juce::Point<float> c, float s, juce::Colour col)
{
    g.setColour (col);
    g.drawLine (c.x - s, c.y - s, c.x + s, c.y + s, 1.4f); g.drawLine (c.x - s, c.y + s, c.x + s, c.y - s, 1.4f);
}
} // namespace ub::theme
