#pragma once
#include "PluginProcessor.h"

class Panel : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit Panel(Clondrums&);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override { return true; }
    void filesDropped(const juce::StringArray& f, int, int) override { if (f.size() > 0) importar(juce::File(f[0])); }
private:
    void elegir(int);
    void importar(const juce::File&);
    void pintarTema();
    void onda(juce::Graphics&, juce::Rectangle<int>, int ini, int fin);
    juce::Colour acento() const;

    Clondrums& p;
    int sel = 0, golpe = -1;
    DrumPad pads[NP];
    juce::TextButton abrir { "IMPORT SONG / DRUMS" }, mute { "MUTE" }, solo { "SOLO" };
    juce::ToggleButton sep { "MULTI OUT" };
    juce::ComboBox temas;
    juce::Slider knob[NC], bpm;
    std::unique_ptr<juce::SliderParameterAttachment> uKnob[NC], uBpm;
    std::unique_ptr<juce::ButtonParameterAttachment> uMute, uSolo, uSep;
    std::unique_ptr<juce::FileChooser> selector;
    const juce::Rectangle<int> editor { 430, 70, 550, 200 }, completa { 20, 500, 960, 85 };
};

class Editor : public juce::AudioProcessorEditor
{
public:
    explicit Editor(Clondrums&);
    void paint(juce::Graphics& g) override { g.fillAll(juce::Colours::black); }
    void resized() override;
private:
    Clondrums& p;
    Panel panel;
};
