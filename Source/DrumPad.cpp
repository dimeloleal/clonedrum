#include "DrumPad.h"

void DrumPad::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced(2.0f);
    g.setColour(elegido ? acento.withAlpha(0.3f) : juce::Colour(0xff15151a));
    g.fillRoundedRectangle(r, 8.0f);
    g.setColour(acento.withAlpha(elegido ? 1.0f : 0.45f));
    g.drawRoundedRectangle(r, 8.0f, elegido ? 2.5f : 1.0f);
    g.setColour(juce::Colours::white);
    g.drawText("C" + juce::String(indice + 1), getLocalBounds().reduced(8), juce::Justification::topLeft);
    g.drawText(NOMBRE[indice], getLocalBounds().reduced(8), juce::Justification::bottomLeft);
}

void DrumPad::mouseDown(const juce::MouseEvent&)
{
    arrastrando = false;
    if (alPulsar) alPulsar(indice);
}

void DrumPad::mouseDrag(const juce::MouseEvent& e)
{
    if (arrastrando || e.getDistanceFromDragStart() < 8) return;
    arrastrando = true;
    if (alArrastrar) alArrastrar(indice);
}
