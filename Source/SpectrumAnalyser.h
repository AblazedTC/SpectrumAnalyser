#pragma once

#include <JuceHeader.h>

//==============================================================================
class AnalyserComponent : public juce::AudioAppComponent,
    private juce::Timer
{
public:
    enum
    {
        fftOrder = 11,
        fftSize = 1 << fftOrder,
        scopeSize = 512
    };

    AnalyserComponent()
        : forwardFFT(fftOrder),
        window(fftSize, juce::dsp::WindowingFunction<float>::hann)
    {
        setOpaque(true);
        setAudioChannels(2, 0);  // 2 input channels, no output channels
        startTimerHz(30);
        setSize(700, 500);
    }

    ~AnalyserComponent() override
    {
        shutdownAudio();
    }

    //==============================================================================
    void prepareToPlay(int, double) override
    {
    }

    void releaseResources() override
    {
    }

    void getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill) override
    {
        if (bufferToFill.buffer->getNumChannels() > 0)
        {
            auto* channelData = bufferToFill.buffer->getReadPointer(0, bufferToFill.startSample);

            for (auto i = 0; i < bufferToFill.numSamples; ++i)
                pushNextSampleIntoFifo(channelData[i]);
        }
    }

    //==============================================================================
    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colours::black);

        g.setOpacity(1.0f);
        g.setColour(juce::Colours::white);

        drawFrame(g);
    }

    void timerCallback() override
    {
        if (nextFFTBlockReady)
        {
            drawNextFrameOfSpectrum();
            nextFFTBlockReady = false;
            repaint();
        }
    }

    void pushNextSampleIntoFifo(float sample) noexcept
    {
        if (fifoIndex == fftSize)
        {
            if (!nextFFTBlockReady)
            {
                juce::zeromem(fftData, sizeof(fftData));
                std::memcpy(fftData, fifo, sizeof(fifo));
                nextFFTBlockReady = true;
            }

            fifoIndex = 0;
        }

        fifo[fifoIndex++] = sample;
    }

    void drawNextFrameOfSpectrum()
    {
        window.multiplyWithWindowingTable(fftData, fftSize);
        forwardFFT.performFrequencyOnlyForwardTransform(fftData);

        auto mindB = -100.0f;
        auto maxdB = 0.0f;

        for (int i = 0; i < scopeSize; ++i)
        {
            auto skewedProportionX =
                1.0f - std::exp(std::log(1.0f - (float)i / (float)scopeSize) * 0.2f);

            auto fftDataIndex =
                juce::jlimit(0, fftSize / 2,
                    (int)(skewedProportionX * (float)fftSize * 0.5f));

            auto level = juce::jmap(
                juce::jlimit(
                    mindB,
                    maxdB,
                    juce::Decibels::gainToDecibels(fftData[fftDataIndex])
                    - juce::Decibels::gainToDecibels((float)fftSize)
                ),
                mindB,
                maxdB,
                0.0f,
                1.0f
            );

            scopeData[i] = level;
        }
    }

    void drawFrame(juce::Graphics& g)
    {
        auto width = getLocalBounds().getWidth();
        auto height = getLocalBounds().getHeight();

        for (int i = 1; i < scopeSize; ++i)
        {
            g.drawLine({
                (float)juce::jmap(i - 1, 0, scopeSize - 1, 0, width),
                juce::jmap(scopeData[i - 1], 0.0f, 1.0f, (float)height, 0.0f),

                (float)juce::jmap(i, 0, scopeSize - 1, 0, width),
                juce::jmap(scopeData[i], 0.0f, 1.0f, (float)height, 0.0f)
                });
        }
    }

private:
    juce::dsp::FFT forwardFFT;
    juce::dsp::WindowingFunction<float> window;

    float fifo[fftSize] = {};
    float fftData[2 * fftSize] = {};
    int fifoIndex = 0;

    bool nextFFTBlockReady = false;
    float scopeData[scopeSize] = {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AnalyserComponent)
};
