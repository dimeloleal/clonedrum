#include "PluginProcessor.h"
#include "PluginEditor.h"

// Corta en golpes y agrupa en un canal los que suenan parecido
static void analizar(Clon& c, float sens)
{
    const int n = c.audio.getNumSamples(), paso = 256, minimo = (int) (c.sr * 0.05);
    float media = 0; int ultimo = -minimo;
    c.golpes = { { 0, 0 } };
    for (int i = 0; i + paso <= n; i += paso)
    {
        const float e = c.audio.getRMSLevel(0, i, paso);
        if (e > 0.015f && e > media * (2.8f - 1.6f * sens) && i - ultimo >= minimo)
        {
            c.golpes.push_back({ juce::jmax(0, i - (int) (c.sr * 0.003)), 0 });
            ultimo = i;
        }
        media = media * 0.85f + e * 0.15f;
    }
    for (int k = 0; k < (int) c.golpes.size(); ++k)
    {
        auto& h = c.golpes[(size_t) k];
        const float* d = c.audio.getReadPointer(0);
        const int hasta = juce::jmin(c.fin(k), h.inicio + (int) (c.sr * 0.05));
        float lp = 0, grave = 0, total = 1.0e-9f; int cruces = 0;
        for (int i = h.inicio + 1; i < hasta; ++i)
        {
            lp += 0.025f * (d[i] - lp);
            grave += lp * lp; total += d[i] * d[i];
            cruces += (d[i] >= 0) != (d[i - 1] >= 0);
        }
        const float brillo = std::sqrt(cruces / (float) juce::jmax(1, hasta - h.inicio));
        const float peso = juce::jmin(1.0f, grave / total);
        const bool largo = c.fin(k) - h.inicio > (int) (c.sr * 0.2);
        // KICK 0, SNARE 1, HAT C 3, HAT O 4, TOM L 5, PERC 1 7
        h.pad = peso > 0.5f ? 0 : brillo > 0.6f ? (largo ? 4 : 3) : peso > 0.25f ? 5 : brillo > 0.3f ? 1 : 7;
    }
}

// TODO modelo ONNX (HTDemucs / MDX-Net): colocar el .onnx en Models/drums.onnx, crear aqui
// la sesion Ort::Session, sustituir el audio por el stem de bateria y devolver true.
// Se llama desde un hilo secundario cuando exista. Sin modelo se corta por transitorios.
static bool separarBateria(juce::AudioBuffer<float>&, double) { return false; }

Clondrums::BusesProperties Clondrums::buses()
{
    auto b = BusesProperties().withOutput("Principal", juce::AudioChannelSet::stereo(), true);
    for (int p = 0; p < NP; ++p) b = b.withOutput("Canal " + juce::String(p + 1), juce::AudioChannelSet::stereo(), true);
    return b;
}

Clondrums::Clondrums() : AudioProcessor(buses())
{
    for (int p = 0; p < NP; ++p)
    {
        const juce::String pre = "c" + juce::String(p + 1) + "_";
        for (int j = 0; j < NC; ++j)
            addParameter(par[p][j] = new juce::AudioParameterFloat({ pre + ID[j], 1 }, pre + ID[j], MINV[j], MAXV[j], DEF[j]));
        addParameter(mudo[p] = new juce::AudioParameterBool({ pre + "mudo", 1 }, pre + "mudo", false));
        addParameter(solo[p] = new juce::AudioParameterBool({ pre + "solo", 1 }, pre + "solo", false));
    }
    addParameter(separar = new juce::AudioParameterBool({ "sep", 1 }, "Salidas separadas", false));
    addParameter(bpm = new juce::AudioParameterFloat({ "bpm", 1 }, "BPM original (0 = sin ajuste)", 0.0f, 250.0f, 0.0f));
}

bool Clondrums::isBusesLayoutSupported(const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    for (const auto& b : l.outputBuses)
        if (! b.isDisabled() && b != juce::AudioChannelSet::stereo()) return false;
    return true;
}

bool Clondrums::cargar(const juce::File& f)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r(fm.createReaderFor(f));
    if (r == nullptr || r->lengthInSamples < 512 || r->lengthInSamples > r->sampleRate * 900) return false;
    const int n = (int) r->lengthInSamples;
    auto c = std::make_unique<Clon>();
    c->audio.setSize(2, n);
    r->read(&c->audio, 0, n, 0, true, true);
    c->sr = r->sampleRate;
    separarBateria(c->audio, c->sr);
    analizar(*c, sens);
    const juce::SpinLock::ScopedLockType l(candado);
    clon = std::move(c); archivo = f;
    for (auto& v : voz) v.pos = -1;
    return true;
}

void Clondrums::sonar(juce::AudioBuffer<float>& buf, int i, int p, double offset, int ini, int fin, float vel)
{
    bool haySolo = false;
    for (auto* s : solo) haySolo = haySolo || s->get();
    if (mudo[p]->get() || (haySolo && ! solo[p]->get())) return;
    const double razon = std::pow(2.0, par[p][2]->get() / 12.0);
    const double leer = ini + (fin - ini) * par[p][8]->get() / 100.0 + offset * razon * clon->sr / getSampleRate();
    const double limite = ini + (fin - ini) * par[p][4]->get() / 100.0;
    const int i0 = (int) leer;
    if (i0 >= (int) limite || i0 >= clon->audio.getNumSamples()) return;
    float g = vel * (par[p][0]->get() <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain(par[p][0]->get()));
    const float atk = par[p][3]->get() * 0.001f * (float) getSampleRate();
    if (atk > 0) g *= juce::jmin(1.0f, (float) offset / atk);
    if (par[p][4]->get() < 99.9f) g *= juce::jmin(1.0f, (float) ((limite - leer) / (clon->sr * 0.005)));
    const float hp = par[p][5]->get(), lp = par[p][6]->get(), drive = par[p][7]->get(), pan = par[p][1]->get();
    const float k = juce::MathConstants<float>::twoPi / (float) getSampleRate();
    auto* propia = getBus(false, p + 1);
    const int bus = separar->get() && propia != nullptr && propia->isEnabled() ? p + 1 : 0;
    for (int ch = 0; ch < 2; ++ch)
    {
        float x = clon->audio.getSample(ch, i0);
        const float frac = (float) (leer - i0);
        if (frac > 0 && i0 + 1 < clon->audio.getNumSamples()) x += frac * (clon->audio.getSample(ch, i0 + 1) - x);
        if (lp < 19999.0f) { zlp[p][ch] += (1.0f - std::exp(-k * lp)) * (x - zlp[p][ch]); x = zlp[p][ch]; }
        if (hp > 20.5f)    { zhp[p][ch] += (1.0f - std::exp(-k * hp)) * (x - zhp[p][ch]); x -= zhp[p][ch]; }
        if (drive > 0) x += drive * (std::tanh(x * 4.0f) - x);
        buf.addSample(getChannelIndexInProcessBlockBuffer(false, bus, ch), i,
                      x * g * juce::jmin(1.0f, ch == 0 ? 1.0f - pan : 1.0f + pan));
    }
}

void Clondrums::processBlock(juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals sinDenormales;
    buf.clear();
    const juce::SpinLock::ScopedTryLockType l(candado);
    if (! l.isLocked() || clon == nullptr) return;
    const int num = (int) clon->golpes.size();

    bool tocando = false; juce::int64 t0 = 0; double escala = 1.0;
    if (auto* cab = getPlayHead())
        if (auto pos = cab->getPosition())
        {
            tocando = pos->getIsPlaying();
            t0 = pos->getTimeInSamples().orFallback(0);
            const double host = pos->getBpm().orFallback(0.0);
            if (bpm->get() > 20.0f && host > 0) escala = bpm->get() / host;
        }
    // posición de cada golpe en la línea de tiempo del proyecto
    const double aHost = getSampleRate() / clon->sr * escala;

    auto lanzar = [this, num](int p, float vel) {
        for (int g = 0; g < num; ++g)
            if (clon->golpes[(size_t) g].pad == p)
            {
                voz[p] = { 0.0, (double) g, vel };
                if (p == 3) voz[4].pos = -1;   // HAT C corta HAT O
                break;
            }
    };
    const int pedido = preview.exchange(-1);
    if (pedido >= 0) lanzar(pedido, 1.0f);
    auto evento = midi.cbegin();
    int k = 0;
    for (int i = 0; i < buf.getNumSamples(); ++i)
    {
        for (; evento != midi.cend() && (*evento).samplePosition <= i; ++evento)
        {
            const auto m = (*evento).getMessage();
            const int p = m.getNoteNumber() - 36;
            if (m.isNoteOn() && p >= 0 && p < NP) lanzar(p, m.getFloatVelocity());
        }
        for (int p = 0; p < NP; ++p)
            if (voz[p].pos >= 0)
            {
                const int g = (int) voz[p].fin;
                if (g < num) sonar(buf, i, p, voz[p].pos, clon->golpes[(size_t) g].inicio, clon->fin(g), voz[p].vel);
                voz[p].pos += 1.0;
                if (voz[p].pos > getSampleRate() * 10) voz[p].pos = -1;
            }
        const double t = (double) (t0 + i);
        if (! tocando || t < 0) continue;
        while (k + 1 < num && clon->golpes[(size_t) k + 1].inicio * aHost <= t) ++k;
        const auto h = clon->golpes[(size_t) k];
        sonar(buf, i, h.pad, t - h.inicio * aHost, h.inicio, clon->fin(k), 1.0f);
    }
}

juce::File Clondrums::exportar(int p) const
{
    if (clon == nullptr) return {};
    const int n = clon->audio.getNumSamples();
    juce::AudioBuffer<float> b(2, n); b.clear();
    for (int k = 0; k < (int) clon->golpes.size(); ++k)
    {
        const int ini = clon->golpes[(size_t) k].inicio;
        if (clon->golpes[(size_t) k].pad == p)
            for (int ch = 0; ch < 2; ++ch) b.copyFrom(ch, ini, clon->audio, ch, ini, clon->fin(k) - ini);
    }
    auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Clondrums");
    dir.createDirectory();
    auto f = dir.getNonexistentChildFile(archivo.getFileNameWithoutExtension() + "_canal" + juce::String(p + 1), ".wav");
    juce::WavAudioFormat wav;
    auto salida = f.createOutputStream();
    if (salida == nullptr) return {};
    std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(salida.get(), clon->sr, 2, 24, {}, 0));
    if (w == nullptr) return {};
    salida.release();
    return w->writeFromAudioSampleBuffer(b, 0, n) ? f : juce::File();
}

void Clondrums::getStateInformation(juce::MemoryBlock& d)
{
    juce::XmlElement x("CLONDRUMS2");
    for (auto* a : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(a)) x.setAttribute(r->getParameterID(), r->getValue());
    x.setAttribute("archivo", archivo.getFullPathName());
    x.setAttribute("sens", sens);
    x.setAttribute("tema", tema);
    x.setAttribute("ancho", ancho);
    x.setAttribute("alto", alto);
    juce::StringArray canales;
    if (clon != nullptr) for (auto& g : clon->golpes) canales.add(juce::String(g.pad));
    x.setAttribute("canales", canales.joinIntoString(","));
    copyXmlToBinary(x, d);
}

void Clondrums::setStateInformation(const void* d, int tam)
{
    auto x = getXmlFromBinary(d, tam);
    if (x == nullptr || ! x->hasTagName("CLONDRUMS2")) return;
    for (auto* a : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(a))
            r->setValueNotifyingHost((float) x->getDoubleAttribute(r->getParameterID(), r->getDefaultValue()));
    sens = (float) x->getDoubleAttribute("sens", 0.6);
    ancho = x->getIntAttribute("ancho", 1000);
    alto = x->getIntAttribute("alto", 600);
    tema = juce::jlimit(0, 4, x->getIntAttribute("tema", 0));
    const juce::File f(x->getStringAttribute("archivo"));
    const auto canales = juce::StringArray::fromTokens(x->getStringAttribute("canales"), ",", "");
    if (f.existsAsFile() && cargar(f) && canales.size() == (int) clon->golpes.size())
        for (int i = 0; i < canales.size(); ++i)
            clon->golpes[(size_t) i].pad = juce::jlimit(0, NP - 1, canales[i].getIntValue());
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Clondrums(); }
