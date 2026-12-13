#include "Theme.h"
#include <map>

namespace msp
{
    using namespace juce;

    Font uiFont (float height, bool bold)
    {
        return Font (FontOptions (height, bold ? Font::bold : Font::plain));
    }

    Point<float> angleDir (float a) { return { std::sin (a), -std::cos (a) }; }

    String formatHz (float f)
    {
        if (f >= 10000.0f) return String (f / 1000.0f, 1) + " kHz";
        if (f >= 1000.0f)  return String (f / 1000.0f, 2) + " kHz";
        return String (roundToInt (f)) + " Hz";
    }

    void fillAngularMetal (Graphics& g, Point<float> c, float r, float base, float amp, Colour tint)
    {
        constexpr int segments = 72;
        const float step = MathConstants<float>::twoPi / (float) segments;
        for (int i = 0; i < segments; ++i)
        {
            const float a = (float) i * step, mid = a + step * 0.5f;
            float b = base + amp * (0.60f * std::cos (2.0f * (mid - 0.65f)) + 0.22f * std::cos (6.0f * mid + 1.1f) + 0.18f * std::cos (4.0f * (mid + 0.3f)));
            b = jlimit (0.0f, 1.0f, b);
            Path wedge;
            wedge.addPieSegment (c.x - r, c.y - r, 2.0f * r, 2.0f * r, a, a + step + 0.015f, 0.0f);
            g.setColour (Colour::fromFloatRGBA (b * tint.getFloatRed(), b * tint.getFloatGreen(), jmin (1.0f, (b * 1.015f + 0.005f) * tint.getFloatBlue()), 1.0f));
            g.fillPath (wedge);
        }
    }

    void drawMLogo (Graphics& g, Rectangle<float> area, float shine)
    {
        auto r = area.withSizeKeepingCentre (jmin (area.getWidth(), area.getHeight()), jmin (area.getWidth(), area.getHeight()));
        const auto c = r.getCentre();
        const float R = r.getWidth() * 0.5f;

        g.setColour (Colours::black.withAlpha (0.45f));
        g.fillEllipse (r.translated (0.0f, R * 0.09f));
        fillAngularMetal (g, c, R, 0.72f, 0.24f);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.drawEllipse (r.reduced (0.5f), jmax (0.8f, R * 0.04f));

        auto inner = r.reduced (R * 0.16f);
        ColourGradient bg (Colour (0xff3d1208), c.x, c.y - R * 0.6f, Colour (0xff120705), c.x, c.y + R * 0.8f, false);
        g.setGradientFill (bg);
        g.fillEllipse (inner);
        ColourGradient glow (Pal::accent.withAlpha (0.6f), c.x, c.y, Pal::accent.withAlpha (0.0f), c.x + R * 0.85f, c.y, true);
        g.setGradientFill (glow);
        g.fillEllipse (inner);
        g.setColour (Pal::accent2.withAlpha (0.7f));
        g.drawEllipse (inner, jmax (0.6f, R * 0.03f));

        g.setFont (uiFont (R * 1.12f, true));
        g.setColour (Colours::black.withAlpha (0.5f));
        g.drawText ("M", inner.translated (0.0f, R * 0.05f), Justification::centred, false);
        g.setColour (Colours::white);
        g.drawText ("M", inner, Justification::centred, false);

        // animowany odblask przesuwający się po szkle
        if (shine > 0.0f && shine < 1.0f)
        {
            Graphics::ScopedSaveState ss (g);
            Path clip; clip.addEllipse (inner);
            g.reduceClipRegion (clip);
            const float x = inner.getX() - R + shine * (inner.getWidth() + 2.0f * R);
            ColourGradient sweep (Colours::white.withAlpha (0.0f), x - R * 0.4f, inner.getY(), Colours::white.withAlpha (0.0f), x + R * 0.4f, inner.getY(), false);
            sweep.addColour (0.5, Colours::white.withAlpha (0.45f));
            g.setGradientFill (sweep);
            g.fillRect (inner);
        }
        ColourGradient gloss (Colours::white.withAlpha (0.25f), c.x, c.y - R, Colours::white.withAlpha (0.0f), c.x, c.y, false);
        g.setGradientFill (gloss);
        g.fillEllipse (inner.withHeight (inner.getHeight() * 0.55f));
    }

    void drawScrew (Graphics& g, Point<float> c, float r, float angle)
    {
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillEllipse (c.x - r + 0.6f, c.y - r + 1.0f, 2.0f * r, 2.0f * r);
        ColourGradient grad (Colour (0xffeeeeee), c.x - r * 0.5f, c.y - r * 0.7f, Colour (0xff6f6f73), c.x + r * 0.6f, c.y + r, true);
        g.setGradientFill (grad);
        g.fillEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.drawEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r, 0.7f);
        const auto d = angleDir (angle);
        const Point<float> p (-d.y, d.x);
        g.setColour (Colour (0xff3a3a3e));
        g.drawLine ({ c - d * (r * 0.65f), c + d * (r * 0.65f) }, r * 0.28f);
        g.drawLine ({ c - p * (r * 0.65f), c + p * (r * 0.65f) }, r * 0.28f);
    }

    namespace
    {
        void woodStrip (Graphics& g, Rectangle<float> r, bool horizontal, Random& rng)
        {
            ColourGradient wood (Colour (0xff6e3b1f), horizontal ? 0.0f : r.getX(), horizontal ? r.getY() : 0.0f,
                                 Colour (0xff3f200f), horizontal ? 0.0f : r.getRight(), horizontal ? r.getBottom() : 0.0f, false);
            wood.addColour (0.45, Colour (0xff8f5530));
            wood.addColour (0.7, Colour (0xff7a4524));
            g.setGradientFill (wood);
            g.fillRect (r);

            const float len = horizontal ? r.getWidth() : r.getHeight();
            const float thick = horizontal ? r.getHeight() : r.getWidth();
            for (int i = 0; i < 60; ++i)
            {
                const float o0 = rng.nextFloat() * thick;
                const float amp = 0.5f + rng.nextFloat() * 2.4f, freq = 0.005f + rng.nextFloat() * 0.02f, ph = rng.nextFloat() * 6.28f;
                Path p; bool first = true;
                for (float t = 0.0f; t <= len; t += 5.0f)
                {
                    const float o = jlimit (0.0f, thick, o0 + amp * std::sin (t * freq + ph) + 0.6f * std::sin (t * freq * 3.7f));
                    const Point<float> pt = horizontal ? Point<float> (r.getX() + t, r.getY() + o) : Point<float> (r.getX() + o, r.getY() + t);
                    if (first) p.startNewSubPath (pt); else p.lineTo (pt);
                    first = false;
                }
                g.setColour ((rng.nextBool() ? Colour (0xff2a1206) : Colour (0xffd09460)).withAlpha (0.08f + rng.nextFloat() * 0.16f));
                g.strokePath (p, PathStrokeType (0.4f + rng.nextFloat() * 1.3f));
            }
            // sęk
            if (rng.nextFloat() < 0.8f)
            {
                const float kx = horizontal ? r.getX() + rng.nextFloat() * len : r.getCentreX();
                const float ky = horizontal ? r.getCentreY() : r.getY() + rng.nextFloat() * len;
                for (int k = 5; k > 0; --k)
                {
                    g.setColour (Colour (0xff2a1206).withAlpha (0.07f));
                    g.drawEllipse (kx - (float) k * 2.2f, ky - (float) k * 0.9f, (float) k * 4.4f, (float) k * 1.8f, 1.0f);
                }
            }
            // lakier
            ColourGradient lac (Colours::white.withAlpha (0.14f), horizontal ? 0.0f : r.getX(), horizontal ? r.getY() : 0.0f,
                                Colours::white.withAlpha (0.0f), horizontal ? 0.0f : r.getX() + thick * 0.6f, horizontal ? r.getY() + thick * 0.6f : 0.0f, false);
            g.setGradientFill (lac);
            g.fillRect (r);
        }
    }

    void drawWoodFrame (Graphics& g, Rectangle<float> o, float t)
    {
        Random rng (1234);
        Graphics::ScopedSaveState ss (g);
        // kształty trapezowe na rogach (połączenia na 45°)
        auto strip = [&] (Rectangle<float> r, bool horizontal, Path clip)
        {
            Graphics::ScopedSaveState s2 (g);
            g.reduceClipRegion (clip);
            woodStrip (g, r, horizontal, rng);
        };
        Path top, bottom, left, right;
        top.addQuadrilateral (o.getX(), o.getY(), o.getRight(), o.getY(), o.getRight() - t, o.getY() + t, o.getX() + t, o.getY() + t);
        bottom.addQuadrilateral (o.getX() + t, o.getBottom() - t, o.getRight() - t, o.getBottom() - t, o.getRight(), o.getBottom(), o.getX(), o.getBottom());
        left.addQuadrilateral (o.getX(), o.getY(), o.getX() + t, o.getY() + t, o.getX() + t, o.getBottom() - t, o.getX(), o.getBottom());
        right.addQuadrilateral (o.getRight() - t, o.getY() + t, o.getRight(), o.getY(), o.getRight(), o.getBottom(), o.getRight() - t, o.getBottom() - t);
        strip ({ o.getX(), o.getY(), o.getWidth(), t }, true, top);
        strip ({ o.getX(), o.getBottom() - t, o.getWidth(), t }, true, bottom);
        strip ({ o.getX(), o.getY(), t, o.getHeight() }, false, left);
        strip ({ o.getRight() - t, o.getY(), t, o.getHeight() }, false, right);

        // fazy i spoiny
        g.setColour (Colours::black.withAlpha (0.45f));
        g.drawLine (o.getX(), o.getY(), o.getX() + t, o.getY() + t, 1.0f);
        g.drawLine (o.getRight(), o.getY(), o.getRight() - t, o.getY() + t, 1.0f);
        g.drawLine (o.getX(), o.getBottom(), o.getX() + t, o.getBottom() - t, 1.0f);
        g.drawLine (o.getRight(), o.getBottom(), o.getRight() - t, o.getBottom() - t, 1.0f);
        g.setColour (Colours::white.withAlpha (0.12f));
        g.drawRect (o.reduced (1.0f), 1.0f);
        g.setColour (Colours::black.withAlpha (0.8f));
        g.drawRect (o.reduced (t - 1.0f), 2.0f);
        // wewnętrzny cień na panel
        for (int i = 0; i < 6; ++i)
        {
            g.setColour (Colours::black.withAlpha (0.12f - (float) i * 0.018f));
            g.drawRect (o.reduced (t + (float) i), 1.0f);
        }
        // śruby w rogach
        const float sr = t * 0.22f;
        drawScrew (g, { o.getX() + t * 0.5f, o.getY() + t * 0.5f }, sr, 0.3f);
        drawScrew (g, { o.getRight() - t * 0.5f, o.getY() + t * 0.5f }, sr, 1.1f);
        drawScrew (g, { o.getX() + t * 0.5f, o.getBottom() - t * 0.5f }, sr, 0.7f);
        drawScrew (g, { o.getRight() - t * 0.5f, o.getBottom() - t * 0.5f }, sr, 2.1f);
    }

    void drawInsetPanel (Graphics& g, Rectangle<float> r, float corner, bool raised)
    {
        if (raised)
        {
            g.setColour (Colours::black.withAlpha (0.45f));
            g.fillRoundedRectangle (r.translated (0.0f, 2.0f), corner);
            ColourGradient bg (Pal::panel2.brighter (0.08f), r.getX(), r.getY(), Pal::panel, r.getX(), r.getBottom(), false);
            g.setGradientFill (bg);
            g.fillRoundedRectangle (r, corner);
            g.setColour (Colours::white.withAlpha (0.08f));
            g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
            g.setColour (Colours::black.withAlpha (0.6f));
            g.drawRoundedRectangle (r.reduced (-0.5f), corner, 1.0f);
        }
        else
        {
            ColourGradient bg (Colour (0xff0c0a0b), r.getX(), r.getY(), Colour (0xff171315), r.getX(), r.getBottom(), false);
            g.setGradientFill (bg);
            g.fillRoundedRectangle (r, corner);
            g.setColour (Colours::black.withAlpha (0.8f));
            g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.2f);
            g.setColour (Colours::white.withAlpha (0.07f));
            g.drawLine (r.getX() + corner, r.getBottom() + 0.5f, r.getRight() - corner, r.getBottom() + 0.5f, 1.0f);
        }
    }

    void drawGlow (Graphics& g, Rectangle<float> r, Colour c, float radius)
    {
        for (int i = 4; i >= 1; --i)
        {
            const float k = radius * (float) i / 4.0f;
            g.setColour (c.withMultipliedAlpha (0.10f));
            g.fillRoundedRectangle (r.expanded (k), k + 2.0f);
        }
    }

    // ---- pokrętło 3D --------------------------------------------------------------------------------
    namespace
    {
        Image renderKnobBody (int px, bool big)
        {
            Image img (Image::ARGB, px, px, true);
            Graphics g (img);
            const float R = (float) px * 0.5f / 1.18f;
            const Point<float> c ((float) px * 0.5f, (float) px * 0.5f - R * 0.04f);

            // miękki cień
            for (int i = 0; i < 8; ++i)
            {
                const float k = 1.0f + (float) i * 0.04f;
                g.setColour (Colours::black.withAlpha (0.09f));
                g.fillEllipse (c.x - R * k + R * 0.05f, c.y - R * k + R * 0.2f, 2.0f * R * k, 2.0f * R * k);
            }
            // radełkowana spódnica
            fillAngularMetal (g, c, R, 0.20f, 0.10f);
            const int teeth = big ? 60 : 40;
            for (int i = 0; i < teeth; ++i)
            {
                const float a = (float) i * MathConstants<float>::twoPi / (float) teeth;
                const auto d = angleDir (a);
                g.setColour ((i % 2) ? Colours::black.withAlpha (0.55f) : Colours::white.withAlpha (0.10f));
                g.drawLine ({ c + d * (R * 0.82f), c + d * (R * 0.985f) }, jmax (0.6f, R * 0.035f));
            }
            g.setColour (Colours::black);
            g.drawEllipse (c.x - R, c.y - R, 2.0f * R, 2.0f * R, jmax (0.8f, R * 0.03f));

            // korpus - czarny połysk
            const float rb = R * 0.80f;
            ColourGradient body (Colour (0xff55505a), c.x - rb * 0.55f, c.y - rb * 0.75f, Colour (0xff050405), c.x + rb * 0.5f, c.y + rb * 0.85f, true);
            g.setGradientFill (body);
            g.fillEllipse (c.x - rb, c.y - rb, 2.0f * rb, 2.0f * rb);

            // pierścień chrom + szczotkowana nakładka
            fillAngularMetal (g, c, R * 0.66f, 0.74f, 0.22f);
            const float rc = R * 0.60f;
            fillAngularMetal (g, c, rc, big ? 0.24f : 0.17f, 0.10f, big ? Colour (0xffffe0d0) : Colours::white);
            ColourGradient cap (Colour (0x00000000), c.x, c.y - rc, Colour (0x70000000), c.x, c.y + rc, false);
            g.setGradientFill (cap);
            g.fillEllipse (c.x - rc, c.y - rc, 2.0f * rc, 2.0f * rc);
            ColourGradient spec (Colours::white.withAlpha (0.32f), c.x - rc * 0.4f, c.y - rc * 0.7f, Colours::white.withAlpha (0.0f), c.x - rc * 0.1f, c.y + rc * 0.1f, true);
            g.setGradientFill (spec);
            g.fillEllipse (c.x - rc, c.y - rc, 2.0f * rc, 2.0f * rc);

            Path arc;
            arc.addCentredArc (c.x, c.y, rb * 0.9f, rb * 0.9f, 0.0f, -2.3f, -0.6f, true);
            g.setColour (Colours::white.withAlpha (0.22f));
            g.strokePath (arc, PathStrokeType (R * 0.06f, PathStrokeType::curved, PathStrokeType::rounded));
            return img;
        }
    }

    void drawKnob3D (Graphics& g, Point<float> c, float R, float angle, Colour accent, bool hover, bool big)
    {
        static std::map<int, Image> cache;
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        const int px = jlimit (8, 1024, roundToInt (R * 2.0f * 1.18f * scale));
        const int key = px * 2 + (big ? 1 : 0);
        auto it = cache.find (key);
        if (it == cache.end())
        {
            if (cache.size() > 64) cache.clear();
            it = cache.emplace (key, renderKnobBody (px, big)).first;
        }
        const float size = R * 2.0f * 1.18f;
        g.setOpacity (1.0f);
        g.drawImage (it->second, Rectangle<float> (c.x - size * 0.5f, c.y - size * 0.5f + R * 0.04f, size, size));

        if (hover)
        {
            g.setColour (accent.withAlpha (0.18f));
            g.fillEllipse (c.x - R * 0.6f, c.y - R * 0.6f, R * 1.2f, R * 1.2f);
        }

        // wskaźnik: świecąca linia w kolorze akcentu
        const auto d = angleDir (angle);
        const auto p1 = c + d * (R * 0.22f), p2 = c + d * (R * 0.92f);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.drawLine ({ p1.translated (R * 0.03f, R * 0.05f), p2.translated (R * 0.03f, R * 0.05f) }, R * 0.11f);
        g.setColour (accent.withAlpha (0.35f));
        g.drawLine ({ p1, p2 }, R * 0.20f);
        g.setColour (accent.brighter (0.5f));
        g.drawLine ({ p1, p2 }, R * 0.08f);
        g.setColour (Colours::white.withAlpha (0.85f));
        g.fillEllipse (p2.x - R * 0.05f, p2.y - R * 0.05f, R * 0.1f, R * 0.1f);
    }
}
