#pragma once

#include <juce_dsp/juce_dsp.h>
#include "Controls.h"

namespace msp
{
    // Operacje na pasmach (dodanie/usunięcie podziału) - przesuwają parametry i cele modulacji
    namespace BandOps
    {
        int  insertSplit (UIContext& ctx, float freq);     // zwraca indeks nowego pasma lub -1
        void removeBand (UIContext& ctx, int band);
    }

    class BandDisplay : public juce::Component, public Animated, public juce::SettableTooltipClient
    {
    public:
        explicit BandDisplay (UIContext& ctx);
        ~BandDisplay() override;

        void paint (juce::Graphics&) override;
        void resized() override;
        void tick (float dt) override;

        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        juce::String getTooltip() override;

        float freqToX (float f) const;
        float xToFreq (float x) const;
        float bandCentreX (int band) const;

    private:
        enum class Hit { None, Handle, Power, Solo, Mute, Plus, Band, Slope };
        struct HitInfo { Hit type = Hit::None; int index = -1; };
        HitInfo hitAt (juce::Point<float> p) const;
        int numBands() const;
        float xoverFreq (int x, bool effective) const;
        juce::Rectangle<float> plot() const;
        float levelToY (float db) const;
        float yToLevel (float y) const;
        void pullAnalyzer();
        void showSlopeMenu (int x);

        UIContext& ctx;
        HitInfo hover, drag;
        float plusX = -1.0f;
        float dragStartValue = 0.0f, dragStartY = 0.0f;
        int dragParam = -1;

        // analizator
        static constexpr int fftOrder = 12, fftSize = 1 << fftOrder;
        juce::dsp::FFT fft { fftOrder };
        juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };
        std::vector<float> ring = std::vector<float> ((size_t) fftSize, 0.0f), fftData = std::vector<float> ((size_t) fftSize * 2, 0.0f);
        int ringPos = 0;
        std::vector<float> spectrum = std::vector<float> (256, -100.0f), peakHold = std::vector<float> (256, -100.0f);
        float heat[kMaxBands] {};
        float selAnim = 0.0f, selX = 0.0f;
    };
}
