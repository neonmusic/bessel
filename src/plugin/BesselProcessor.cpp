#include "BesselProcessor.h"
#include "BesselEditor.h"
#include "../engine/FmGenerate.h"

BesselProcessor::BesselProcessor()
    : AudioProcessor (BusesProperties().withInput ("Audio planet", juce::AudioChannelSet::stereo(), false)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "BESSEL", BesselParams::createLayout())
{
    slotA = slotB = FactorySounds::init();

    // Una manopola girata a mano: il suono non è più quello di fabbrica (l'asterisco accanto al nome). Le manopole
    // SIMPLE e MORPH no: stanno sopra il suono
    for (auto* parameter : getParameters())
        parameter->addListener (this);
}

void BesselProcessor::parameterValueChanged (int index, float)
{
    if (applying)
        return;

    if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (getParameters()[index]))
    {
        const auto& id = p->paramID;

        if (id.startsWith ("simple_") || id.startsWith ("moda_") || id.startsWith ("modb_") || id.startsWith ("amp_") || id.startsWith ("morph")
            || id == "safe_output")
            return;
    }

    edited = true;
}

void BesselProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    monoRight.assign ((size_t) std::max (samplesPerBlock, 4096), 0.0f);
    sidechainMono.assign (monoRight.size(), 0.0f);
    engine.prepare (sampleRate);
    effects.prepare (sampleRate);
    safeOutput.prepare (sampleRate);
    safeOutput.reset();
    dcCoefficient = (float) std::exp (-juce::MathConstants<double>::twoPi * 10.0 / sampleRate);
    dcIn = dcOut = 0.0f;
    volume.reset (sampleRate, 0.03);
}

bool BesselProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // L'ingresso (AUDIO PLANET) può essere spento, mono o stereo
    const auto out = layouts.getMainOutputChannelSet();
    const auto in = layouts.getMainInputChannelSet();
    return (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono())
        && (in.isDisabled() || in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

void BesselProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
        engine.noteOn (m.getNoteNumber(), m.getVelocity());
    else if (m.isNoteOff())
        engine.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())
        engine.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isController() && m.getControllerNumber() == 1)
        engine.setModWheel ((float) m.getControllerValue() / 127.0f);
    else if (m.isSustainPedalOn())
        engine.setSustain (true);
    else if (m.isSustainPedalOff())
        engine.setSustain (false);
    else if (m.isAllNotesOff())
        engine.allNotesOff();
    else if (m.isAllSoundOff())
        engine.allSoundOff();
}

void BesselProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const auto numSamples = buffer.getNumSamples();

    // AUDIO PLANET: l'audio che entra (mono), prima che il buffer diventi l'uscita
    const auto inputs = std::min (getTotalNumInputChannels(), buffer.getNumChannels());

    if ((int) sidechainMono.size() < numSamples)
        sidechainMono.resize ((size_t) numSamples); // solo se la DAW manda un blocco più grande di quello annunciato

    std::fill (sidechainMono.begin(), sidechainMono.begin() + numSamples, 0.0f);

    for (int c = 0; c < inputs; ++c)
        juce::FloatVectorOperations::addWithMultiply (sidechainMono.data(), buffer.getReadPointer (c), 1.0f / (float) inputs, numSamples);

    buffer.clear();

    keyboard.processNextMidiBuffer (midi, 0, numSamples, true);

    if (panicRequested.exchange (false))
        engine.allSoundOff();

    BesselParams::read (state, patch);
    BesselParams::readSimple (state, simple);
    BesselParams::readMorph (state, morphSettings);

    {
        const juce::SpinLock::ScopedLockType lock (slotLock);
        playA = editingB ? slotA : patch;
        playB = editingB ? patch : slotB;
    }

    const auto withB = hasB.load();
    engine.setSounds (playA, withB ? &playB : nullptr, simple, morphSettings);

    // Gli effetti di tutto lo strumento seguono la manopola MORPH
    effectSettings = playA;

    if (withB)
        Fm::morphEffects (effectSettings, playB, morphSettings.amount);

    double bpm = 120.0, ppq = 0.0;
    auto isPlaying = false;

    if (auto* head = getPlayHead())
        if (const auto position = head->getPosition())
        {
            if (const auto tempo = position->getBpm())
                bpm = *tempo;

            if (const auto where = position->getPpqPosition())
                ppq = *where;

            isPlaying = position->getIsPlaying();
        }

    engine.setTransport (bpm, ppq, isPlaying);

    const auto volumeDb = withB ? playA.volumeDb + (playB.volumeDb - playA.volumeDb) * morphSettings.amount : playA.volumeDb;
    volume.setTargetValue (juce::Decibels::decibelsToGain (volumeDb, -40.0f));
    safeOutput.setEnabled (state.getRawParameterValue ("safe_output")->load() > 0.5f);

    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    if (right == nullptr)
    {
        if ((int) monoRight.size() < numSamples)
            monoRight.resize ((size_t) numSamples); // solo se la DAW manda un blocco più grande di quello annunciato

        std::fill (monoRight.begin(), monoRight.begin() + numSamples, 0.0f);
        right = monoRight.data();
    }

    int position = 0;

    for (const auto metadata : midi)
    {
        const auto at = juce::jlimit (0, numSamples, metadata.samplePosition);

        if (at > position)
        {
            engine.setSidechain (sidechainMono.data() + position);
            engine.render (left + position, right + position, at - position);
        }

        position = std::max (position, at);
        handleMidi (metadata.getMessage());
    }

    if (position < numSamples)
    {
        engine.setSidechain (sidechainMono.data() + position);
        engine.render (left + position, right + position, numSamples - position);
    }

    // Il condensatore che toglie la continua (le voci sono mono: uguale nei due canali), poi gli effetti (stereo), il
    // volume e un pezzo per l'oscilloscopio della pagina FX
    for (int n = 0; n < numSamples; ++n)
    {
        const auto x = left[n];
        dcOut = x - dcIn + dcCoefficient * dcOut;
        dcIn = x;
        left[n] = right[n] = dcOut;
    }

    effects.process (left, right, numSamples, effectSettings, bpm);
    auto write = scopeWrite.load (std::memory_order_relaxed);

    for (int n = 0; n < numSamples; ++n)
    {
        const auto gain = volume.getNextValue();
        left[n] *= gain;
        right[n] *= gain;
        scope[0][(size_t) write].store (left[n], std::memory_order_relaxed);
        scope[1][(size_t) write].store (right[n], std::memory_order_relaxed);
        scope[2][(size_t) write].store (sidechainMono[(size_t) n], std::memory_order_relaxed);
        write = (write + 1) % scopeSize;

        if (buffer.getNumChannels() == 1)
            left[n] = 0.5f * (left[n] + right[n]);
    }

    scopeWrite.store (write, std::memory_order_relaxed);

    safeOutput.process (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), numSamples);
}

juce::AudioProcessorEditor* BesselProcessor::createEditor()
{
    return new BesselEditor (*this);
}

void BesselProcessor::applySound (const Fm::Patch& sound, const juce::String& name)
{
    applying = true;
    BesselParams::write (state, sound);
    applying = false;
    (editingB ? soundNameB : soundName) = name;
    edited = false;
}

Fm::Patch BesselProcessor::soundOf (bool b)
{
    if (b == editingB.load())
    {
        Fm::Patch current;
        BesselParams::read (state, current);
        return current;
    }

    const juce::SpinLock::ScopedLockType lock (slotLock);
    return b ? slotB : slotA;
}

void BesselProcessor::remember (const BesselLibrary::Entry& entry)
{
    generated.push_back (entry);

    if (generated.size() > 100)
        generated.erase (generated.begin());

    for (size_t i = 0; i < generated.size(); ++i)
        generated[i].number = (int) i + 1;
}

void BesselProcessor::generateSound (const juce::String& style, bool intoB)
{
    auto chosen = Fm::styleFromName (style.toStdString());

    if (chosen == Fm::Style::count)
        chosen = (Fm::Style) random.nextInt ((int) Fm::Style::count);

    const auto made = Fm::generate (chosen, (uint64_t) random.nextInt64());
    BesselLibrary::Entry entry { juce::String (made.name), Fm::styleName (chosen), made.patch };
    remember (entry);
    loadInto (intoB, entry.patch, entry.name);
    generateStyle = style;

    if (intoB == editingB.load())
        collection = "generated";
}

void BesselProcessor::mutateSound (float amount, bool fromB, bool intoB)
{
    if (fromB && ! hasB)
        fromB = false;

    const auto source = soundOf (fromB);
    auto name = nameOf (fromB);

    // Il suono di partenza resta nella lista (◀ ci torna)
    juce::String style;

    for (const auto& s : FactorySounds::all())
        if (s.name == name)
            style = s.style;

    for (const auto& e : generated)
        if (e.name == name)
            style = e.style;

    if (generated.empty() || generated.back().name != name || (fromB == editingB.load() && edited.load()))
        remember ({ name, style, source });

    // Le mutazioni si contano: "Glass Tines ~1", "Glass Tines ~2"...
    const auto base = name.containsChar ('~') && name.fromLastOccurrenceOf ("~", false, false).containsOnly ("0123456789")
                          ? name.upToLastOccurrenceOf (" ~", false, false) : name;
    int count = 1;

    for (const auto& e : generated)
        if (e.name.startsWith (base + " ~"))
            ++count;

    name = base + " ~" + juce::String (count);

    BesselLibrary::Entry entry { name, style, Fm::mutate (source, amount, (uint64_t) random.nextInt64()) };
    remember (entry);
    loadInto (intoB, entry.patch, entry.name);

    if (intoB == editingB.load())
        collection = "generated";
}

void BesselProcessor::setEditingB (bool b)
{
    if (b == editingB.load())
        return;

    if (b && ! hasB)
        copyAToB();

    Fm::Patch current;
    BesselParams::read (state, current);
    Fm::Patch target;

    {
        const juce::SpinLock::ScopedLockType lock (slotLock);
        (editingB ? slotB : slotA) = current;
        target = b ? slotB : slotA;
        editingB = b;
    }

    const auto wasEdited = edited.load();
    applying = true;
    BesselParams::write (state, target);
    applying = false;
    edited = wasEdited;
}

void BesselProcessor::loadInto (bool intoB, const Fm::Patch& sound, const juce::String& name)
{
    if (intoB == editingB.load())
    {
        applySound (sound, name);
    }
    else
    {
        const juce::SpinLock::ScopedLockType lock (slotLock);
        (intoB ? slotB : slotA) = sound;
    }

    if (intoB)
    {
        soundNameB = name;
        hasB = true;
    }
    else
    {
        soundName = name;
    }
}

void BesselProcessor::copyAToB()
{
    loadInto (true, soundOf (false), soundName + " (B)");
}

void BesselProcessor::swapAB()
{
    if (! hasB)
        return;

    const auto a = soundOf (false), b = soundOf (true);
    const auto nameA = soundName, nameB = soundNameB;
    loadInto (false, b, nameB);
    loadInto (true, a, nameA);
}

void BesselProcessor::clearB()
{
    setEditingB (false);
    hasB = false;
    soundNameB.clear();
}

Fm::Patch BesselProcessor::effectiveSound()
{
    Fm::Simple s;
    Fm::MorphSettings m;
    BesselParams::readSimple (state, s);
    BesselParams::readMorph (state, m);
    auto sound = hasB ? Fm::morph (soundOf (false), soundOf (true), m.amount, m.harmonic) : soundOf (false);
    Fm::applySimple (sound, s);
    return sound;
}

void BesselProcessor::setCurrentProgram (int index)
{
    const auto& sounds = FactorySounds::all();

    if (! juce::isPositiveAndBelow (index, (int) sounds.size()))
        return;

    currentProgram = index;
    collection = "factory";
    applySound (sounds[(size_t) index].patch, sounds[(size_t) index].name);
}

const juce::String BesselProcessor::getProgramName (int index)
{
    const auto& sounds = FactorySounds::all();
    return juce::isPositiveAndBelow (index, (int) sounds.size()) ? sounds[(size_t) index].name : juce::String();
}

void BesselProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto copy = state.copyState();
    copy.setProperty ("soundName", soundName, nullptr);
    copy.setProperty ("soundNameB", soundNameB, nullptr);
    copy.setProperty ("hasB", hasB.load(), nullptr);
    copy.setProperty ("editingB", editingB.load(), nullptr);
    copy.setProperty ("page", page == Page::classic ? "classic" : page == Page::library ? "library" : page == Page::fx ? "fx" : page == Page::gravity ? "gravity" : page == Page::lab ? "lab" : "simple", nullptr);
    copy.setProperty ("collection", collection, nullptr);

    // Il cassetto che non si sta modificando (l'altro sono le manopole)
    {
        const juce::SpinLock::ScopedLockType lock (slotLock);
        copy.removeChild (copy.getChildWithName ("Slot"), nullptr);
        copy.appendChild (BesselParams::toTree (editingB ? slotA : slotB, "Slot"), nullptr);
    }
    copy.setProperty ("edited", edited.load(), nullptr);
    copy.setProperty ("editorWidth", editorSize.x, nullptr);
    copy.setProperty ("editorHeight", editorSize.y, nullptr);

    if (auto xml = copy.createXml())
        copyXmlToBinary (*xml, destination);
}

void BesselProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        if (! xml->hasTagName (state.state.getType()))
            return;

        applying = true;
        state.replaceState (juce::ValueTree::fromXml (*xml));
        applying = false;
        soundName = state.state.getProperty ("soundName", "Init").toString();
        soundNameB = state.state.getProperty ("soundNameB", "").toString();
        const auto shown = state.state.getProperty ("page", "simple").toString();
        page = shown == "classic" ? Page::classic : shown == "library" ? Page::library : shown == "fx" ? Page::fx : shown == "gravity" ? Page::gravity : shown == "lab" ? Page::lab : Page::simple;
        collection = state.state.getProperty ("collection", "factory").toString();

        {
            const juce::SpinLock::ScopedLockType lock (slotLock);
            editingB = (bool) state.state.getProperty ("editingB", false);
            hasB = (bool) state.state.getProperty ("hasB", false);
            const auto slot = state.state.getChildWithName ("Slot");
            (editingB ? slotA : slotB) = slot.isValid() ? BesselParams::fromTree (slot) : FactorySounds::init();
        }
        edited = (bool) state.state.getProperty ("edited", false);
        editorSize = { (int) state.state.getProperty ("editorWidth", 0), (int) state.state.getProperty ("editorHeight", 0) };
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BesselProcessor();
}
