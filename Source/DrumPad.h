#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

constexpr int NP = 16, NC = 9;
inline const char* ID[NC] = { "vol", "pan", "tune", "atk", "dur", "hp", "lp", "drive", "start" };
inline const char* ROTULO[NC] = { "Volumen dB", "Paneo", "Afinación", "Ataque ms", "Duración %", "Corte graves", "Corte agudos", "Saturación", "Inicio %" };
inline const float MINV[NC] = { -60, -1, -24, 0, 1, 20, 200, 0, 0 };
inline const float MAXV[NC] = { 12, 1, 24, 50, 100, 2000, 20000, 1, 99 };
inline const float DEF[NC]  = { 0, 0, 0, 0, 100, 20, 20000, 0, 0 };

inline juce::String u(const char* t) { return juce::String::fromUTF8(t); }

struct Golpe { int inicio, pad; };
struct Clon { juce::AudioBuffer<float> audio; std::vector<Golpe> golpes; double sr = 44100;
    int fin(int k) const { return k + 1 < (int) golpes.size() ? golpes[(size_t) k + 1].inicio : audio.getNumSamples(); } };


inline const char* NOMBRE[NP] = { "KICK", "SNARE", "CLAP", "HAT C", "HAT O", "TOM L", "TOM H", "PERC 1",
    "PERC 2", "SHAKER", "RIM", "808", "FX 1", "FX 2", "LOOP", "VOX CHOP" };

class DrumPad : public juce::Component
{
public:
    int indice = 0;
    bool elegido = false;
    juce::Colour acento;
    std::function<void(int)> alPulsar, alArrastrar;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
private:
    bool arrastrando = false;
};
