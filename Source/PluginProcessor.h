#pragma once
#include "DrumPad.h"

class Clondrums : public juce::AudioProcessor
{
public:
    juce::AudioParameterFloat* par[NP][NC];
    juce::AudioParameterBool* mudo[NP];
    juce::AudioParameterBool* solo[NP];
    juce::AudioParameterBool* separar;
    juce::AudioParameterFloat* bpm;
    std::unique_ptr<Clon> clon;
    juce::SpinLock candado;
    juce::File archivo;
    float sens = 0.6f;
    int ancho = 1000, alto = 600, tema = 0;
    std::atomic<int> preview { -1 };
    struct Voz { double pos = -1, fin = 0; float vel = 0; } voz[NP];
    float zlp[NP][2] {}, zhp[NP][2] {};

    static BusesProperties buses();
    Clondrums();

    bool isBusesLayoutSupported(const BusesLayout& l) const override;

    bool cargar(const juce::File& f);

    void prepareToPlay(double, int) override {}
    void releaseResources() override {}

    // Una muestra de un canal: afinación, ataque, duración, filtros, saturación, volumen y paneo
    void sonar(juce::AudioBuffer<float>& buf, int i, int p, double offset, int ini, int fin, float vel);

    void processBlock(juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi) override;

    juce::File exportar(int p) const;

    juce::AudioProcessorEditor* createEditor() override;

    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Dimelo Leal Drum Clone"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& d) override;
    void setStateInformation(const void* d, int tam) override;
};

