// Il plugin: manopole, suoni di fabbrica come programmi, MIDI, stato salvato e ricaricato.

#include "../src/plugin/BesselLibrary.h"
#include "../src/plugin/BesselProcessor.h"
#include "TestAudio.h"
#include "TestCheck.h"

namespace
{
    // Suona una nota col plugin intero e restituisce il canale sinistro
    std::vector<float> play (BesselProcessor& plugin, int note, double seconds)
    {
        std::vector<float> out;
        juce::AudioBuffer<float> block (2, 512);
        const auto blocks = (int) (seconds * 48000.0 / 512.0);

        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi;

            if (b == 0)
                midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 100);

            if (b == blocks / 2)
                midi.addEvent (juce::MidiMessage::noteOff (1, note), 0);

            block.clear();
            plugin.processBlock (block, midi);

            for (int i = 0; i < 512; ++i)
                out.push_back (block.getSample (0, i));
        }

        return out;
    }
}

void runPluginTests()
{
    std::cout << "\nPlugin\n";
    BesselProcessor plugin;
    plugin.prepareToPlay (48000.0, 512);

    check (plugin.getParameters().size() > 250, juce::String (plugin.getParameters().size()) + " manopole per la DAW");
    check (plugin.getNumPrograms() == (int) FactorySounds::all().size() && plugin.getProgramName (1) == "Glass Tines",
           juce::String (plugin.getNumPrograms()) + " suoni di fabbrica come programmi");

    const auto init = play (plugin, 69, 1.0);
    check (TestAudio::peak (init) > 0.2f && TestAudio::peak (init) < 0.3f, "Init: un seno (picco " + juce::String (TestAudio::peak (init), 3) + ")");

    for (int i = 1; i < plugin.getNumPrograms(); ++i)
    {
        plugin.setCurrentProgram (i);
        const auto s = play (plugin, 57, 1.5);
        auto finite = true;

        for (auto x : s)
            finite = finite && std::isfinite (x);

        check (finite && TestAudio::peak (s) > 0.03f && TestAudio::peak (s) <= 0.9f, plugin.getProgramName (i) + " suona dal plugin (picco "
                                                                                       + juce::String (TestAudio::peak (s), 3) + ")");
    }

    // Lo stato: un suono, una manopola cambiata, il nome con l'asterisco
    for (int i = 0; i < plugin.getNumPrograms(); ++i)
        if (plugin.getProgramName (i) == "Solid Bass")
            plugin.setCurrentProgram (i);

    check (plugin.soundName == "Solid Bass" && ! plugin.edited, "suono caricato: Solid Bass, non modificato");
    BesselParams::set (plugin.state, BesselParams::opId (1, "level"), 42.0f);
    check (plugin.edited.load(), "una manopola girata: il suono risulta modificato (asterisco)");

    juce::MemoryBlock saved;
    plugin.getStateInformation (saved);
    BesselProcessor second;
    second.prepareToPlay (48000.0, 512);
    second.setStateInformation (saved.getData(), (int) saved.getSize());
    check (std::abs (BesselParams::get (second.state, BesselParams::opId (1, "level")) - 42.0f) < 0.01f && second.soundName == "Solid Bass" && second.edited.load(),
           "stato salvato e ricaricato: livello, nome, asterisco");

    // Leggere e scrivere tutte le manopole è un giro chiuso
    Fm::Patch a, b;
    BesselParams::read (plugin.state, a);
    BesselParams::write (second.state, a);
    BesselParams::read (second.state, b);
    check (a.algorithm == b.algorithm && a.op[2].rates[1] == b.op[2].rates[1] && a.op[5].coarse == b.op[5].coarse && a.lfoSpeed == b.lfoSpeed,
           "manopole lette e riscritte: lo stesso suono");

    // I cassetti di MORPH: B si carica, EDIT B mostra B sulle manopole, EDIT A torna ad A; tutto resta nello stato
    BesselProcessor morph;
    morph.prepareToPlay (48000.0, 512);
    morph.setCurrentProgram (1);                                         // A = Glass Tines
    morph.loadInto (true, FactorySounds::find ("Night Choir")->patch, "Night Choir"); // B = Night Choir
    check (morph.hasSoundB() && ! morph.isEditingB() && (int) BesselParams::get (morph.state, "algorithm") == 4, "B caricato, le manopole mostrano ancora A");
    morph.setEditingB (true);
    check ((int) BesselParams::get (morph.state, "algorithm") == Fm::numClassic + 2, "EDIT B: le manopole mostrano B (NEW 03)");
    BesselParams::set (morph.state, BesselParams::opId (0, "level"), 50.0f);
    morph.setEditingB (false);
    check ((int) BesselParams::get (morph.state, "algorithm") == 4 && std::abs (morph.soundOf (true).op[0].level - 50.0f) < 0.01f,
           "EDIT A: tornano le manopole di A, e B ricorda la modifica");

    juce::MemoryBlock morphState;
    morph.getStateInformation (morphState);
    BesselProcessor reloaded;
    reloaded.prepareToPlay (48000.0, 512);
    reloaded.setStateInformation (morphState.getData(), (int) morphState.getSize());
    check (reloaded.hasSoundB() && reloaded.nameOf (true) == "Night Choir" && std::abs (reloaded.soundOf (true).op[0].level - 50.0f) < 0.01f,
           "stato con MORPH salvato e ricaricato: B c'è ancora, col suo nome e la modifica");

    BesselParams::set (morph.state, "morph", 1.0f);
    const auto atB = play (morph, 57, 1.0);
    check (TestAudio::peak (atB) > 0.03f, "MORPH a 1 dal plugin: suona B (picco " + juce::String (TestAudio::peak (atB), 3) + ")");
    morph.swapAB();
    check (morph.nameOf (false) == "Night Choir" && morph.nameOf (true) == "Glass Tines", "SWAP: A e B si scambiano");

    // L'inviluppo del pitch passa dalle manopole e torna
    Fm::Patch pitched = FactorySounds::init(), pitchedBack;
    pitched.pitchLevels[0] = 72.0f;
    pitched.pitchRates[1] = 55.0f;
    BesselParams::write (second.state, pitched);
    BesselParams::read (second.state, pitchedBack);
    check (std::abs (pitchedBack.pitchLevels[0] - 72.0f) < 0.01f && std::abs (pitchedBack.pitchRates[1] - 55.0f) < 0.01f && std::abs (pitchedBack.pitchLevels[3] - 50.0f) < 0.01f,
           "inviluppo del pitch: manopole lette e riscritte (" + juce::String (pitchedBack.pitchLevels[0], 4) + ")");

    // LIBRARY: un suono dei miei come file (in test-wav, non nella cartella vera) e un banco .syx esportato e riletto
    BesselLibrary::Entry mine { "Test Sound", "BELL", FactorySounds::find ("Tubular Glow")->patch };
    const auto file = TestAudio::folder().getChildFile ("test-sound" + BesselLibrary::extension());
    const auto saved2 = BesselLibrary::saveFile (mine, file);
    const auto loaded = BesselLibrary::loadFile (file);
    check (saved2 && loaded && loaded->name == "Test Sound" && loaded->style == "BELL" && loaded->patch.algorithm == mine.patch.algorithm
               && loaded->patch.op[1].fine == mine.patch.op[1].fine && loaded->patch.volumeDb == mine.patch.volumeDb,
           "MINE: un suono salvato in un file .bessel e riletto");

    const auto syxFile = TestAudio::folder().getChildFile ("factory-test.syx");
    const auto exported = BesselLibrary::exportBank (BesselLibrary::factory().sounds, syxFile);
    const auto bank = BesselLibrary::loadBank (syxFile);
    check (exported.wasOk() && bank && bank->sounds.size() == 32 && bank->sounds[1].name == "Glass Tine" && bank->id == "bank:factory-test.syx",
           "BANKS: i suoni di fabbrica esportati in .syx e riletti come banco (32 voci)");
    check (BesselLibrary::find ("factory:BASS") && BesselLibrary::find ("factory:BASS")->sounds.front().name == "Solid Bass", "la raccolta FACTORY · BASS");
}
