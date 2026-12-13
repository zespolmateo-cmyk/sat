#include "BandDisplay.h"
#include "PluginProcessor.h"

namespace msp
{
    using namespace juce;

    // =================================================================================================
    namespace BandOps
    {
        static void remapSlots (UIContext& ctx, std::function<int (int)> bandMap, std::function<int (int)> xoverMap)
        {
            auto mod = ctx.proc.modTree.get();
            for (int k = mod.getNumChildren(); --k >= 0;)
            {
                auto c = mod.getChild (k);
                if (! c.hasType (ModIds::slot)) continue;
                const auto tgt = c.getProperty (ModIds::tgt).toString();
                if (! tgt.startsWith ("p:")) continue;
                const auto id = tgt.substring (2);
                if (id.startsWithChar ('b') && id.containsChar ('_'))
                {
                    const int n = id.substring (1, id.indexOfChar ('_')).getIntValue() - 1;
                    const int m = bandMap (n);
                    if (m < 0) mod.removeChild (c, &ctx.proc.undoManager);
                    else if (m != n) c.setProperty (ModIds::tgt, "p:b" + String (m + 1) + id.fromFirstOccurrenceOf ("_", true, false), &ctx.proc.undoManager);
                }
                else if (id.startsWithChar ('x') && id.containsChar ('_'))
                {
                    const int n = id.substring (1, id.indexOfChar ('_')).getIntValue() - 1;
                    const int m = xoverMap (n);
                    if (m < 0) mod.removeChild (c, &ctx.proc.undoManager);
                    else if (m != n) c.setProperty (ModIds::tgt, "p:x" + String (m + 1) + id.fromFirstOccurrenceOf ("_", true, false), &ctx.proc.undoManager);
                }
            }
        }

        struct Snapshot
        {
            float band[kMaxBands][16];
            float freq[kMaxXovers]; float slope[kMaxXovers];
            int nb;
        };

        static Snapshot take (UIContext& ctx)
        {
            auto& p = ctx.proc;
            const auto& ix = p.table.idx;
            Snapshot s;
            s.nb = juce::roundToInt (p.getReal (ix.bands));
            for (int b = 0; b < kMaxBands; ++b) for (int k = 0; k < 16; ++k) s.band[b][k] = p.getReal (ix.band[b][k]);
            for (int x = 0; x < kMaxXovers; ++x) { s.freq[x] = p.getReal (ix.xFreq[x]); s.slope[x] = p.getReal (ix.xSlope[x]); }
            return s;
        }

        static void writeBand (UIContext& ctx, int b, const float* v)
        {
            for (int k = 0; k < 16; ++k) ctx.proc.setReal (ctx.proc.table.idx.band[b][k], v[k]);
        }

        int insertSplit (UIContext& ctx, float freq)
        {
            auto s = take (ctx);
            const int nb = s.nb;
            if (nb >= kMaxBands) return -1;
            int p = 0;
            while (p < nb - 1 && s.freq[p] < freq) ++p;
            const float lo = p > 0 ? s.freq[p - 1] : 20.0f, hi = p < nb - 1 ? s.freq[p] : 20000.0f;
            freq = jlimit (lo * 1.15f, hi / 1.15f, freq);
            if (lo * 1.15f > hi / 1.15f) return -1;

            ctx.proc.undoManager.beginNewTransaction ("Add band");
            for (int j = nb; j > p + 1; --j) writeBand (ctx, j, s.band[j - 1]);
            writeBand (ctx, p + 1, s.band[p]);
            for (int i = nb - 1; i > p; --i)
            {
                ctx.proc.setReal (ctx.proc.table.idx.xFreq[i], s.freq[i - 1]);
                ctx.proc.setReal (ctx.proc.table.idx.xSlope[i], s.slope[i - 1]);
            }
            ctx.proc.setReal (ctx.proc.table.idx.xFreq[p], freq);
            ctx.proc.setReal (ctx.proc.table.idx.xSlope[p], p > 0 ? s.slope[p - 1] : (nb > 1 ? s.slope[0] : 2.0f));
            remapSlots (ctx, [p] (int b) { return b > p ? b + 1 : b; }, [p] (int x) { return x >= p ? x + 1 : x; });
            ctx.proc.setReal (ctx.proc.table.idx.bands, (float) (nb + 1));
            ctx.modChanged.sendChangeMessage();
            return p + 1;
        }

        void removeBand (UIContext& ctx, int b)
        {
            auto s = take (ctx);
            const int nb = s.nb;
            if (nb <= 1 || ! isPositiveAndBelow (b, nb)) return;
            const int r = b > 0 ? b - 1 : 0;

            ctx.proc.undoManager.beginNewTransaction ("Remove band");
            remapSlots (ctx, [b] (int j) { return j == b ? -1 : (j > b ? j - 1 : j); }, [r] (int x) { return x == r ? -1 : (x > r ? x - 1 : x); });
            ctx.proc.setReal (ctx.proc.table.idx.bands, (float) (nb - 1));
            for (int j = b; j < nb - 1; ++j) writeBand (ctx, j, s.band[j + 1]);
            for (int i = r; i < nb - 2; ++i)
            {
                ctx.proc.setReal (ctx.proc.table.idx.xFreq[i], s.freq[i + 1]);
                ctx.proc.setReal (ctx.proc.table.idx.xSlope[i], s.slope[i + 1]);
            }
            // zwolnione pasmo wraca do ustawień domyślnych
            for (int k = 0; k < 16; ++k)
            {
                const int pi = ctx.proc.table.idx.band[nb - 1][k];
                ctx.proc.setReal (pi, ctx.proc.table[pi].def);
            }
            ctx.modChanged.sendChangeMessage();
        }
    }

    // =================================================================================================
    BandDisplay::BandDisplay (UIContext& c) : ctx (c)
    {
        ctx.addAnimated (this);
        setRepaintsOnMouseActivity (false);
    }

    BandDisplay::~BandDisplay() { ctx.removeAnimated (this); }

    void BandDisplay::resized() {}

    Rectangle<float> BandDisplay::plot() const { return getLocalBounds().toFloat().reduced (6.0f); }

    int BandDisplay::numBands() const { return ctx.proc.engine.getActiveBands() > 0 ? jlimit (1, kMaxBands, roundToInt (ctx.proc.getReal (ctx.proc.table.idx.bands))) : 1; }

    float BandDisplay::xoverFreq (int x, bool effective) const
    {
        return effective ? ctx.proc.engine.xoverEff[x].load() : ctx.proc.getReal (ctx.proc.table.idx.xFreq[x]);
    }

    float BandDisplay::freqToX (float f) const
    {
        const auto p = plot();
        return p.getX() + p.getWidth() * std::log (jmax (20.0f, f) / 20.0f) / std::log (1000.0f);
    }

    float BandDisplay::xToFreq (float x) const
    {
        const auto p = plot();
        return 20.0f * std::pow (1000.0f, jlimit (0.0f, 1.0f, (x - p.getX()) / p.getWidth()));
    }

    float BandDisplay::levelToY (float db) const
    {
        const auto p = plot();
        const float top = p.getY() + 48.0f, bottom = p.getBottom() - 40.0f;
        return jmap (jlimit (-36.0f, 18.0f, db), -36.0f, 18.0f, bottom, top);
    }

    float BandDisplay::yToLevel (float y) const
    {
        const auto p = plot();
        const float top = p.getY() + 48.0f, bottom = p.getBottom() - 40.0f;
        return jmap (y, bottom, top, -36.0f, 18.0f);
    }

    float BandDisplay::bandCentreX (int b) const
    {
        const int nb = numBands();
        const auto p = plot();
        const float x0 = b == 0 ? p.getX() : freqToX (xoverFreq (b - 1, false));
        const float x1 = b >= nb - 1 ? p.getRight() : freqToX (xoverFreq (b, false));
        return 0.5f * (x0 + x1);
    }

    BandDisplay::HitInfo BandDisplay::hitAt (Point<float> pt) const
    {
        const auto p = plot();
        const int nb = numBands();
        if (! p.contains (pt)) return {};

        for (int x = 0; x < nb - 1; ++x)
        {
            const float lx = freqToX (xoverFreq (x, false));
            if (std::abs (pt.x - lx) < 7.0f && pt.y > p.getY() + 26.0f && pt.y < p.getBottom() - 30.0f)
                return { std::abs (pt.y - (p.getY() + 66.0f)) < 9.0f ? Hit::Slope : Hit::Handle, x };
        }
        for (int b = 0; b < nb; ++b)
        {
            const float x0 = b == 0 ? p.getX() : freqToX (xoverFreq (b - 1, false));
            const float x1 = b >= nb - 1 ? p.getRight() : freqToX (xoverFreq (b, false));
            if (pt.x < x0 || pt.x >= x1) continue;
            if (pt.y < p.getY() + 24.0f)
            {
                if (pt.x < x0 + 22.0f) return { Hit::Power, b };
                if (x1 - x0 > 70.0f)
                {
                    if (pt.x > x1 - 40.0f && pt.x < x1 - 21.0f) return { Hit::Solo, b };
                    if (pt.x >= x1 - 21.0f) return { Hit::Mute, b };
                }
                return { Hit::Band, b };
            }
            if (pt.y > p.getBottom() - 30.0f && nb < kMaxBands) return { Hit::Plus, b };
            return { Hit::Band, b };
        }
        return {};
    }

    void BandDisplay::pullAnalyzer()
    {
        auto& fifo = ctx.proc.engine.analyzerFifo;
        const auto& buf = ctx.proc.engine.analyzerBuf;
        int s1, n1, s2, n2;
        fifo.prepareToRead (fifo.getNumReady(), s1, n1, s2, n2);
        auto push = [this] (float v) { ring[(size_t) ringPos] = v; ringPos = (ringPos + 1) % fftSize; };
        for (int i = 0; i < n1; ++i) push (buf[(size_t) (s1 + i)]);
        for (int i = 0; i < n2; ++i) push (buf[(size_t) (s2 + i)]);
        fifo.finishedRead (n1 + n2);
    }

    void BandDisplay::tick (float dt)
    {
        pullAnalyzer();
        for (int i = 0; i < fftSize; ++i) fftData[(size_t) i] = ring[(size_t) ((ringPos + i) % fftSize)];
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
        window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (fftData.data(), true);

        const double fs = ctx.proc.getSampleRateSafe();
        const float decay = 42.0f * dt;
        const int np = (int) spectrum.size();
        for (int i = 0; i < np; ++i)
        {
            const float f0 = 20.0f * std::pow (1000.0f, (float) i / (float) np);
            const float f1 = 20.0f * std::pow (1000.0f, (float) (i + 1) / (float) np);
            int b0 = jlimit (1, fftSize / 2 - 1, (int) (f0 / fs * fftSize));
            int b1 = jlimit (b0, fftSize / 2 - 1, (int) (f1 / fs * fftSize));
            float mag = 0.0f;
            for (int b = b0; b <= b1; ++b) mag = jmax (mag, fftData[(size_t) b]);
            const float fc = std::sqrt (f0 * f1);
            float db = 20.0f * std::log10 (mag / (fftSize * 0.25f) + 1.0e-9f) + 3.0f * std::log2 (fc / 1000.0f);
            spectrum[(size_t) i] = db > spectrum[(size_t) i] ? spectrum[(size_t) i] + 0.6f * (db - spectrum[(size_t) i]) : jmax (db, spectrum[(size_t) i] - decay);
            peakHold[(size_t) i] = jmax (spectrum[(size_t) i], peakHold[(size_t) i] - decay * 0.35f);
        }

        const int nb = numBands();
        for (int b = 0; b < kMaxBands; ++b)
        {
            const float drive = b < nb ? ctx.proc.getReal (ctx.proc.table.idx.band[b][bpDrive]) * 0.01f : 0.0f;
            const float act = jlimit (0.0f, 1.0f, ctx.proc.engine.bandActivity[b].load() * 3.0f);
            const float target = drive * (0.35f + 0.65f * act);
            heat[b] += (target - heat[b]) * jmin (1.0f, dt * 6.0f);
        }
        const float sx = bandCentreX (jlimit (0, nb - 1, ctx.selectedBand));
        selX += (sx - selX) * jmin (1.0f, dt * 12.0f);
        if (isShowing()) repaint();
    }

    void BandDisplay::paint (Graphics& g)
    {
        const auto& ix = ctx.proc.table.idx;
        auto& proc = ctx.proc;
        const auto p = plot();
        drawInsetPanel (g, getLocalBounds().toFloat(), 8.0f);
        const int nb = numBands();
        const bool anySolo = [&] { for (int b = 0; b < nb; ++b) if (proc.getBaseNorm (ix.band[b][bpSolo]) > 0.5f) return true; return false; }();

        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (p.toNearestInt());

        // siatka
        g.setFont (uiFont (10.5f));
        for (float f : { 30.0f, 50.0f, 100.0f, 200.0f, 300.0f, 500.0f, 1000.0f, 2000.0f, 3000.0f, 5000.0f, 10000.0f, 20000.0f })
        {
            const float x = freqToX (f);
            const bool major = exactlyEqual (f, 100.0f) || exactlyEqual (f, 1000.0f) || exactlyEqual (f, 10000.0f);
            g.setColour (Colours::white.withAlpha (major ? 0.09f : 0.045f));
            g.drawVerticalLine ((int) x, p.getY() + 24.0f, p.getBottom());
            if (f < 20000.0f)
            {
                g.setColour (Pal::textFaint);
                g.drawText (f >= 1000.0f ? String ((int) (f / 1000.0f)) + "k" : String ((int) f), Rectangle<float> (x + 2.0f, p.getBottom() - 14.0f, 30.0f, 12.0f), Justification::left, false);
            }
        }
        for (float db : { -12.0f, 0.0f, 12.0f })
        {
            const float y = levelToY (db);
            g.setColour (Colours::white.withAlpha (exactlyEqual (db, 0.0f) ? 0.07f : 0.035f));
            g.drawHorizontalLine ((int) y, p.getX(), p.getRight());
        }

        // pasma: tło, żar saturacji, nagłówki, poziom
        for (int b = 0; b < nb; ++b)
        {
            const float x0 = b == 0 ? p.getX() : freqToX (xoverFreq (b - 1, true));
            const float x1 = b >= nb - 1 ? p.getRight() : freqToX (xoverFreq (b, true));
            const auto col = Pal::band (b);
            const bool on = proc.getBaseNorm (ix.band[b][bpOn]) > 0.5f;
            const bool solo = proc.getBaseNorm (ix.band[b][bpSolo]) > 0.5f;
            const bool mute = proc.getBaseNorm (ix.band[b][bpMute]) > 0.5f;
            const bool audible = anySolo ? solo : ! mute;
            const bool sel = b == ctx.selectedBand;
            const auto region = Rectangle<float> (x0, p.getY(), x1 - x0, p.getHeight());

            g.setColour (col.withAlpha (sel ? 0.10f : 0.035f));
            g.fillRect (region);

            // żar: gradient od dołu, falująca krawędź
            if (on && heat[b] > 0.005f)
            {
                const float hgt = p.getHeight() * (0.14f + 0.62f * heat[b]);
                Path flame;
                flame.startNewSubPath (x0, p.getBottom());
                for (float x = x0; x <= x1; x += 4.0f)
                {
                    const float w = std::sin (x * 0.045f + ctx.time * 3.1f) * 0.5f + std::sin (x * 0.11f - ctx.time * 4.7f) * 0.35f;
                    flame.lineTo (x, p.getBottom() - hgt * (0.85f + 0.15f * w));
                }
                flame.lineTo (x1, p.getBottom());
                flame.closeSubPath();
                const float k = audible ? 1.0f : 0.25f;
                ColourGradient hg (col.withAlpha (0.0f), 0.0f, p.getBottom() - hgt, Pal::accent.withAlpha (k * jmin (0.8f, 0.35f + 0.6f * heat[b])), 0.0f, p.getBottom(), false);
                hg.addColour (0.45, col.withAlpha (k * jmin (0.6f, 0.2f + 0.5f * heat[b])));
                hg.addColour (0.85, Pal::accent2.withAlpha (k * jmin (0.7f, 0.3f + 0.5f * heat[b])));
                g.setGradientFill (hg);
                g.fillPath (flame);
            }

            // nagłówek
            auto head = Rectangle<float> (x0 + 1.0f, p.getY(), x1 - x0 - 2.0f, 22.0f);
            g.setColour (col.withAlpha (sel ? 0.45f : 0.2f));
            g.fillRoundedRectangle (head, 4.0f);
            if (sel)
            {
                g.setColour (col);
                g.drawRoundedRectangle (head.reduced (0.5f), 4.0f, 1.2f);
            }
            // przycisk zasilania
            {
                auto pw = Rectangle<float> (x0 + 4.0f, p.getY() + 4.0f, 14.0f, 14.0f);
                g.setColour (on ? col.brighter (0.4f) : Pal::textFaint);
                Path pp; pp.addCentredArc (pw.getCentreX(), pw.getCentreY(), 5.0f, 5.0f, 0.0f, 0.6f, MathConstants<float>::twoPi - 0.6f, true);
                g.strokePath (pp, PathStrokeType (1.6f));
                g.drawLine (pw.getCentreX(), pw.getY() + 1.0f, pw.getCentreX(), pw.getCentreY(), 1.6f);
            }
            const float w = x1 - x0;
            auto nameArea = head.withTrimmedLeft (20.0f).withTrimmedRight (w > 70.0f ? 42.0f : 2.0f);
            g.setColour (on ? Colours::white : Pal::textFaint);
            g.setFont (uiFont (12.0f, true));
            const int style = roundToInt (proc.getReal (ix.band[b][bpStyle]));
            g.drawFittedText (w > 120.0f ? styleDef (style).name : String (b + 1), nameArea.toNearestInt(), Justification::centred, 1, 0.7f);
            if (w > 70.0f)
            {
                auto sb = Rectangle<float> (x1 - 40.0f, p.getY() + 3.0f, 17.0f, 16.0f);
                auto mb = Rectangle<float> (x1 - 21.0f, p.getY() + 3.0f, 17.0f, 16.0f);
                g.setColour (solo ? Colour (0xffffd34a) : Colours::black.withAlpha (0.35f));
                g.fillRoundedRectangle (sb, 3.0f);
                g.setColour (mute ? Colour (0xff4aa6ff) : Colours::black.withAlpha (0.35f));
                g.fillRoundedRectangle (mb, 3.0f);
                g.setFont (uiFont (11.0f, true));
                g.setColour (solo ? Colours::black : Pal::textDim);
                g.drawText ("S", sb, Justification::centred, false);
                g.setColour (mute ? Colours::black : Pal::textDim);
                g.drawText ("M", mb, Justification::centred, false);
            }

            // linia poziomu
            const float lvl = proc.getReal (ix.band[b][bpLevel]);
            const float ly = levelToY (lvl <= -59.9f ? -36.0f : lvl);
            const bool hoverBand = hover.type == Hit::Band && hover.index == b;
            g.setColour (col.withAlpha (hoverBand || (drag.type == Hit::Band && drag.index == b) ? 1.0f : 0.7f));
            g.drawLine (x0 + 8.0f, ly, x1 - 8.0f, ly, 2.0f);
            g.fillRoundedRectangle (Rectangle<float> (0.5f * (x0 + x1) - 12.0f, ly - 3.0f, 24.0f, 6.0f), 3.0f);
            if (hoverBand || (drag.type == Hit::Band && drag.index == b))
            {
                const bool alt = ModifierKeys::currentModifiers.isAltDown();
                const String txt = alt ? "Drive " + String (roundToInt (proc.getReal (ix.band[b][bpDrive]))) + "%"
                                       : "Level " + proc.table.valueText (ix.band[b][bpLevel], lvl);
                g.setFont (uiFont (12.0f, true));
                g.setColour (Colours::white);
                g.drawText (txt, Rectangle<float> (0.5f * (x0 + x1) - 60.0f, ly - 20.0f, 120.0f, 14.0f), Justification::centred, false);
            }
            if (! audible || ! on)
            {
                g.setColour (Colours::black.withAlpha (0.35f));
                g.fillRect (region.withTrimmedTop (22.0f));
            }
        }

        // analizator
        {
            Path fill, line;
            const int np = (int) spectrum.size();
            const float yTop = p.getY() + 26.0f, yBot = p.getBottom();
            auto yFor = [&] (float db) { return jmap (jlimit (-90.0f, 0.0f, db), -90.0f, 0.0f, yBot, yTop); };
            fill.startNewSubPath (p.getX(), yBot);
            for (int i = 0; i < np; ++i)
            {
                const float x = p.getX() + p.getWidth() * ((float) i + 0.5f) / (float) np;
                const float y = yFor (spectrum[(size_t) i]);
                fill.lineTo (x, y);
                if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
            }
            fill.lineTo (p.getRight(), yBot);
            fill.closeSubPath();
            ColourGradient sg (Pal::cream.withAlpha (0.20f), 0.0f, yTop, Pal::cream.withAlpha (0.01f), 0.0f, yBot, false);
            g.setGradientFill (sg);
            g.fillPath (fill);
            g.setColour (Pal::cream.withAlpha (0.55f));
            g.strokePath (line, PathStrokeType (1.2f));
            Path peak;
            for (int i = 0; i < np; ++i)
            {
                const float x = p.getX() + p.getWidth() * ((float) i + 0.5f) / (float) np;
                if (i == 0) peak.startNewSubPath (x, yFor (peakHold[(size_t) i])); else peak.lineTo (x, yFor (peakHold[(size_t) i]));
            }
            g.setColour (Pal::accent2.withAlpha (0.25f));
            g.strokePath (peak, PathStrokeType (0.8f));
        }

        // zwrotnice
        for (int x = 0; x < nb - 1; ++x)
        {
            const float fBase = xoverFreq (x, false), fEff = xoverFreq (x, true);
            const float lx = freqToX (fBase), ex = freqToX (fEff);
            const bool hot = (hover.type == Hit::Handle || hover.type == Hit::Slope) && hover.index == x;
            const bool dragging = drag.type == Hit::Handle && drag.index == x;
            const auto col = Pal::band (x).interpolatedWith (Pal::band (x + 1), 0.5f);
            if (std::abs (ex - lx) > 0.5f)
            {
                g.setColour (Pal::source (1).withAlpha (0.8f));
                g.drawLine (ex, p.getY() + 24.0f, ex, p.getBottom(), 1.0f);
            }
            g.setColour (Colours::white.withAlpha (hot || dragging ? 0.9f : 0.45f));
            g.drawLine (lx, p.getY() + 24.0f, lx, p.getBottom(), hot || dragging ? 2.0f : 1.2f);
            const auto hc = Point<float> (lx, p.getY() + 40.0f);
            if (hot || dragging)
            {
                g.setColour (col.withAlpha (0.3f));
                g.fillEllipse (hc.x - 12.0f, hc.y - 12.0f, 24.0f, 24.0f);
            }
            ColourGradient hg (Colours::white, hc.x - 4.0f, hc.y - 5.0f, col.darker (0.4f), hc.x + 4.0f, hc.y + 6.0f, true);
            g.setGradientFill (hg);
            g.fillEllipse (hc.x - 7.0f, hc.y - 7.0f, 14.0f, 14.0f);
            g.setColour (Colours::black.withAlpha (0.7f));
            g.drawEllipse (hc.x - 7.0f, hc.y - 7.0f, 14.0f, 14.0f, 1.0f);
            const int slope = roundToInt (proc.getReal (ix.xSlope[x]));
            g.setFont (uiFont (10.5f, true));
            auto sr = Rectangle<float> (lx - 15.0f, p.getY() + 58.0f, 30.0f, 15.0f);
            g.setColour (Colours::black.withAlpha (hover.type == Hit::Slope && hover.index == x ? 0.85f : 0.55f));
            g.fillRoundedRectangle (sr, 3.0f);
            g.setColour (Pal::text);
            g.drawText (String (6 << slope), sr, Justification::centred, false);
            if (hot || dragging)
            {
                g.setColour (Colours::white);
                g.setFont (uiFont (12.0f, true));
                g.drawText (formatHz (fBase), Rectangle<float> (lx - 40.0f, p.getY() + 76.0f, 80.0f, 14.0f), Justification::centred, false);
            }
        }

        // "+" dodaj podział
        if (hover.type == Hit::Plus && nb < kMaxBands && plusX > 0.0f)
        {
            const auto c = Point<float> (plusX, p.getBottom() - 15.0f);
            const float pulse = 0.5f + 0.5f * std::sin (ctx.time * 6.0f);
            g.setColour (Pal::accent.withAlpha (0.25f + 0.2f * pulse));
            g.fillEllipse (c.x - 13.0f, c.y - 13.0f, 26.0f, 26.0f);
            g.setColour (Pal::accent);
            g.fillEllipse (c.x - 9.0f, c.y - 9.0f, 18.0f, 18.0f);
            g.setColour (Colours::white);
            g.drawLine (c.x - 4.5f, c.y, c.x + 4.5f, c.y, 2.0f);
            g.drawLine (c.x, c.y - 4.5f, c.x, c.y + 4.5f, 2.0f);
            g.setColour (Colours::white.withAlpha (0.4f));
            g.drawVerticalLine ((int) plusX, p.getY() + 24.0f, p.getBottom() - 28.0f);
            g.setFont (uiFont (11.0f, true));
            g.drawText (formatHz (xToFreq (plusX)), Rectangle<float> (plusX - 40.0f, p.getBottom() - 46.0f, 80.0f, 14.0f), Justification::centred, false);
        }

        // znacznik wybranego pasma (przesuwa się płynnie)
        {
            Path tri;
            tri.addTriangle (selX - 8.0f, p.getBottom() + 6.0f, selX + 8.0f, p.getBottom() + 6.0f, selX, p.getBottom() - 3.0f);
            g.setColour (Pal::band (ctx.selectedBand));
            g.fillPath (tri);
        }
    }

    void BandDisplay::mouseMove (const MouseEvent& e)
    {
        const auto h = hitAt (e.position);
        plusX = e.position.x;
        if (h.type != hover.type || h.index != hover.index || h.type == Hit::Plus)
        {
            hover = h;
            setMouseCursor (h.type == Hit::Handle ? MouseCursor::LeftRightResizeCursor
                          : h.type == Hit::Band ? MouseCursor::UpDownResizeCursor
                          : (h.type == Hit::None ? MouseCursor::NormalCursor : MouseCursor::PointingHandCursor));
        }
    }

    void BandDisplay::mouseExit (const MouseEvent&) { hover = {}; }

    void BandDisplay::showSlopeMenu (int x)
    {
        PopupMenu m;
        m.addSectionHeader (PL ("Nachylenie zwrotnicy"));
        const int cur = roundToInt (ctx.proc.getReal (ctx.proc.table.idx.xSlope[x]));
        for (int i = 0; i < 4; ++i) m.addItem (i + 1, slopeNames()[i], true, i == cur);
        m.addSeparator();
        m.addItem (10, PL ("Usuń podział"));
        SafePointer<BandDisplay> safe (this);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, x] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r >= 1 && r <= 4) safe->ctx.proc.setReal (safe->ctx.proc.table.idx.xSlope[x], (float) (r - 1));
            if (r == 10) { BandOps::removeBand (safe->ctx, x + 1); if (safe->ctx.selectBand) safe->ctx.selectBand (jmin (safe->ctx.selectedBand, x)); }
        });
    }

    void BandDisplay::mouseDown (const MouseEvent& e)
    {
        const auto h = hitAt (e.position);
        const auto& ix = ctx.proc.table.idx;
        drag = {};
        dragParam = -1;
        if (h.type == Hit::None) return;

        if (e.mods.isPopupMenu() && (h.type == Hit::Handle || h.type == Hit::Slope)) { showSlopeMenu (h.index); return; }

        switch (h.type)
        {
            case Hit::Slope:
            {
                const int cur = roundToInt (ctx.proc.getReal (ix.xSlope[h.index]));
                ctx.proc.setReal (ix.xSlope[h.index], (float) ((cur + 1) % 4));
                break;
            }
            case Hit::Handle:
                drag = h;
                dragParam = ix.xFreq[h.index];
                ctx.proc.param (dragParam)->beginChangeGesture();
                break;
            case Hit::Power:
            case Hit::Solo:
            case Hit::Mute:
            {
                const int k = h.type == Hit::Power ? bpOn : h.type == Hit::Solo ? bpSolo : bpMute;
                const int pi = ix.band[h.index][k];
                ctx.proc.setReal (pi, ctx.proc.getBaseNorm (pi) > 0.5f ? 0.0f : 1.0f);
                if (ctx.selectBand) ctx.selectBand (h.index);
                break;
            }
            case Hit::Plus:
            {
                const int nb = BandOps::insertSplit (ctx, xToFreq (e.position.x));
                if (nb >= 0 && ctx.selectBand) ctx.selectBand (nb);
                break;
            }
            case Hit::Band:
            {
                if (ctx.selectBand) ctx.selectBand (h.index);
                if (e.mods.isPopupMenu()) break;
                drag = h;
                dragParam = e.mods.isAltDown() ? ix.band[h.index][bpDrive] : ix.band[h.index][bpLevel];
                dragStartValue = ctx.proc.getReal (dragParam);
                dragStartY = e.position.y;
                ctx.proc.param (dragParam)->beginChangeGesture();
                break;
            }
            case Hit::None:
            default: break;
        }
    }

    void BandDisplay::mouseDrag (const MouseEvent& e)
    {
        if (dragParam < 0) return;
        auto* prm = ctx.proc.param (dragParam);
        const auto& ix = ctx.proc.table.idx;
        if (drag.type == Hit::Handle)
        {
            const int x = drag.index, nb = numBands();
            const float lo = x > 0 ? ctx.proc.getReal (ix.xFreq[x - 1]) * 1.12f : 20.0f;
            const float hi = x < nb - 2 ? ctx.proc.getReal (ix.xFreq[x + 1]) / 1.12f : 20000.0f;
            const float f = jlimit (lo, hi, xToFreq (e.position.x));
            prm->setValueNotifyingHost (prm->convertTo0to1 (f));
        }
        else if (drag.type == Hit::Band)
        {
            const float dy = dragStartY - e.position.y;
            const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
            float v;
            if (dragParam == ix.band[drag.index][bpDrive]) v = jlimit (0.0f, 100.0f, dragStartValue + dy * 0.4f * fine);
            else v = jlimit (-60.0f, 36.0f, (dragStartValue <= -59.9f ? -36.0f : dragStartValue) + dy * (54.0f / jmax (60.0f, plot().getHeight() - 88.0f)) * fine);
            prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        }
    }

    void BandDisplay::mouseUp (const MouseEvent&)
    {
        if (dragParam >= 0) ctx.proc.param (dragParam)->endChangeGesture();
        dragParam = -1;
        drag = {};
    }

    void BandDisplay::mouseDoubleClick (const MouseEvent& e)
    {
        const auto h = hitAt (e.position);
        if (h.type == Hit::Handle)
        {
            BandOps::removeBand (ctx, h.index + 1);
            if (ctx.selectBand) ctx.selectBand (jmin (ctx.selectedBand, h.index));
        }
        else if (h.type == Hit::Band)
            ctx.proc.setReal (ctx.proc.table.idx.band[h.index][bpLevel], 0.0f);
    }

    void BandDisplay::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
    {
        const auto h = hitAt (e.position);
        if (h.type != Hit::Band) return;
        const int pi = ctx.proc.table.idx.band[h.index][bpDrive];
        ctx.proc.setReal (pi, jlimit (0.0f, 100.0f, ctx.proc.getReal (pi) + w.deltaY * 20.0f));
    }

    String BandDisplay::getTooltip()
    {
        switch (hover.type)
        {
            case Hit::Handle: return PL ("Zwrotnica: przeciągnij, aby zmienić częstotliwość. Prawy klik: nachylenie (6/12/24/48 dB/okt). Dwuklik: usuń podział.");
            case Hit::Slope:  return PL ("Nachylenie zwrotnicy - kliknij, aby przełączyć 6 / 12 / 24 / 48 dB/okt.");
            case Hit::Power:  return PL ("Włącz / wyłącz przetwarzanie pasma (wyłączone pasmo przechodzi bez zmian).");
            case Hit::Solo:   return PL ("Solo pasma - słuchasz tylko wybranych pasm.");
            case Hit::Mute:   return PL ("Wycisz pasmo.");
            case Hit::Plus:   return PL ("Kliknij, aby dodać podział pasma w tym miejscu (maks. 6 pasm).");
            case Hit::Band:   return PL ("Kliknij, aby wybrać pasmo. Przeciągnij w pionie: poziom pasma, z Alt: drive. Kółko myszy: drive. Dwuklik: poziom 0 dB.");
            case Hit::None:
            default:          return PL ("Wyświetlacz pasm z analizatorem widma i animacją saturacji.");
        }
    }
}
