#include "PluginEditor.h"

static const char* EN[NC] = { "VOLUME", "PAN", "PITCH", "ATTACK", "END", "HIGHPASS", "LOWPASS", "DRIVE", "START" };

juce::Colour Panel::acento() const
{
    const juce::uint32 c[] = { 0xffff4d5a, 0xff3d9bff, 0xff3ddc84, 0xffb477ff, 0xffd9b45a };
    return juce::Colour(c[juce::jlimit(0, 4, p.tema)]);
}

Panel::Panel(Clondrums& pr) : p(pr)
{
    for (auto* c : std::initializer_list<juce::Component*> { &abrir, &mute, &solo, &sep, &temas, &bpm })
        addAndMakeVisible(c);
    temas.addItemList({ "Red", "Blue", "Green", "Purple", "Gold" }, 1);
    temas.setSelectedId(p.tema + 1, juce::dontSendNotification);
    temas.onChange = [this] { p.tema = temas.getSelectedId() - 1; pintarTema(); };
    abrir.onClick = [this] {
        selector = std::make_unique<juce::FileChooser>("Import", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3");
        selector->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) importar(fc.getResult()); });
    };
    uSep = std::make_unique<juce::ButtonParameterAttachment>(*p.separar, sep);
    uBpm = std::make_unique<juce::SliderParameterAttachment>(*p.bpm, bpm);
    mute.setClickingTogglesState(true);
    solo.setClickingTogglesState(true);
    for (int i = 0; i < NP; ++i)
    {
        auto& d = pads[i];
        d.indice = i;
        d.alPulsar = [this](int n) { elegir(n); p.preview = n; };
        d.alArrastrar = [this](int n) {
            const auto f = p.exportar(n);
            if (f.existsAsFile())
                juce::DragAndDropContainer::performExternalDragDropOfFiles({ f.getFullPathName() }, false, this);
        };
        addAndMakeVisible(d);
        d.setBounds(20 + (i % 4) * 98, 70 + (i / 4) * 105, 96, 102);
    }
    for (int j = 0; j < NC; ++j)
    {
        addAndMakeVisible(knob[j]);
        knob[j].setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        knob[j].setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 18);
        knob[j].setBounds(430 + (j % 5) * 110, 290 + (j / 5) * 100, 100, 80);
    }
    abrir.setBounds(430, 18, 190, 32);
    bpm.setBounds(705, 18, 150, 32);
    temas.setBounds(880, 18, 100, 32);
    mute.setBounds(870, 400, 50, 28);
    solo.setBounds(925, 400, 50, 28);
    sep.setBounds(870, 440, 110, 28);
    setSize(1000, 600);
    elegir(0);
    pintarTema();
}

void Panel::pintarTema()
{
    for (auto& d : pads) { d.acento = acento(); d.repaint(); }
    for (auto& k : knob) k.setColour(juce::Slider::rotarySliderFillColourId, acento());
    for (auto* b : { &abrir, &mute, &solo }) b->setColour(juce::TextButton::buttonOnColourId, acento().darker());
    repaint();
}

void Panel::elegir(int n)
{
    sel = n;
    golpe = -1;
    if (p.clon != nullptr)
        for (int k = 0; k < (int) p.clon->golpes.size() && golpe < 0; ++k)
            if (p.clon->golpes[(size_t) k].pad == n) golpe = k;
    for (int j = 0; j < NC; ++j)
    {
        uKnob[j].reset();
        uKnob[j] = std::make_unique<juce::SliderParameterAttachment>(*p.par[n][j], knob[j]);
    }
    uMute.reset(); uSolo.reset();
    uMute = std::make_unique<juce::ButtonParameterAttachment>(*p.mudo[n], mute);
    uSolo = std::make_unique<juce::ButtonParameterAttachment>(*p.solo[n], solo);
    for (int i = 0; i < NP; ++i) { pads[i].elegido = i == n; pads[i].repaint(); }
    repaint();
}

void Panel::importar(const juce::File& f)
{
    abrir.setButtonText(p.cargar(f) ? "IMPORT SONG / DRUMS" : "IMPORT FAILED");
    elegir(sel);
}

void Panel::onda(juce::Graphics& g, juce::Rectangle<int> r, int ini, int fin)
{
    const juce::int64 n = fin - ini;
    for (int x = 0; x < r.getWidth(); ++x)
    {
        const int a = ini + (int) (n * x / r.getWidth());
        const int b = ini + (int) (n * (x + 1) / r.getWidth());
        const float h = p.clon->audio.getMagnitude(a, juce::jmax(1, juce::jmin(b, fin) - a)) * r.getHeight() * 0.48f;
        g.drawVerticalLine(r.getX() + x, r.getCentreY() - h, r.getCentreY() + h + 1);
    }
}

void Panel::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff0a0a0d));
    g.setColour(acento());
    g.setFont(juce::Font(juce::FontOptions(26.0f, juce::Font::bold)));
    g.drawText("DIMELO LEAL  DRUM CLONE", 20, 15, 400, 36, juce::Justification::centredLeft);
    g.setFont(juce::Font(juce::FontOptions(14.0f)));
    g.drawText("BPM", 650, 18, 50, 32, juce::Justification::centredRight);
    g.setColour(juce::Colours::white);
    for (int j = 0; j < NC; ++j)
        g.drawText(EN[j], 430 + (j % 5) * 110, 372 + (j / 5) * 100, 100, 16, juce::Justification::centred);
    g.setColour(juce::Colour(0xff141419));
    g.fillRect(editor);
    g.fillRect(completa);
    if (p.clon == nullptr)
    {
        g.setColour(juce::Colours::grey);
        g.drawText("DRAG & DROP DRUMS HERE", completa, juce::Justification::centred);
        return;
    }
    g.setColour(acento().withAlpha(0.7f));
    onda(g, completa, 0, p.clon->audio.getNumSamples());
    if (golpe < 0 || golpe >= (int) p.clon->golpes.size()) return;
    g.setColour(acento());
    onda(g, editor, p.clon->golpes[(size_t) golpe].inicio, p.clon->fin(golpe));
    g.setColour(juce::Colours::white);
    for (int j : { 8, 4 })   // marcadores START y END
        g.fillRect(editor.getX() + (int) (p.par[sel][j]->get() * 0.01f * (editor.getWidth() - 2)),
                   editor.getY(), 2, editor.getHeight());
}

// Arrastrar en la onda grande mueve el marcador mas cercano
void Panel::mouseDown(const juce::MouseEvent& e) { mouseDrag(e); }

void Panel::mouseDrag(const juce::MouseEvent& e)
{
    if (! editor.contains(e.getMouseDownPosition())) return;
    auto pos = [this](int x) { return juce::jlimit(0.0f, 100.0f, (x - editor.getX()) * 100.0f / editor.getWidth()); };
    const float origen = pos(e.getMouseDownPosition().x);
    const bool inicio = std::abs(origen - p.par[sel][8]->get()) < std::abs(origen - p.par[sel][4]->get());
    knob[inicio ? 8 : 4].setValue(pos(e.x));
    repaint();
}

Editor::Editor(Clondrums& pr) : AudioProcessorEditor(pr), p(pr), panel(pr)
{
    const int w = p.ancho, h = p.alto;
    addAndMakeVisible(panel);
    setResizable(true, true);
    setResizeLimits(800, 500, 1920, 1200);
    setSize(w, h);
}

void Editor::resized()
{
    const float e = juce::jmin(getWidth() / 1000.0f, getHeight() / 600.0f);
    panel.setTransform(juce::AffineTransform::scale(e)
                           .translated((getWidth() - 1000 * e) * 0.5f, (getHeight() - 600 * e) * 0.5f));
    p.ancho = getWidth();
    p.alto = getHeight();
}

juce::AudioProcessorEditor* Clondrums::createEditor() { return new Editor(*this); }
