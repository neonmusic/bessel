// Disegna la finestra del plugin in un'immagine PNG, per guardarla senza aprire una DAW. Suona prima un accordo (così
// i misuratori e i LED hanno qualcosa da mostrare).
// Uso: EditorSnapshot <file.png> [larghezza altezza [sound=<nome> | classic | pitch | morph | library[=<raccolta>] | fx | gravity | lab]]

#include "../src/plugin/BesselEditor.h"

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;

    if (argc < 2)
        return 2;

    BesselProcessor plugin;
    plugin.prepareToPlay (48000.0, 512);
    plugin.setCurrentProgram (1);

    const juce::String mode = argc >= 5 ? argv[4] : "";

    // Un suono di fabbrica, per nome: "sound=Night Choir"
    if (mode.startsWith ("sound="))
    {
        const auto& sounds = FactorySounds::all();

        for (size_t i = 0; i < sounds.size(); ++i)
            if (sounds[i].name == mode.fromFirstOccurrenceOf ("=", false, false))
                plugin.setCurrentProgram ((int) i);
    }

    // La pagina CLASSIC (pitch: con l'inviluppo del pitch); LIBRARY; o MORPH a metà fra Glass Tines e Night Choir, con
    // qualche manopola SIMPLE girata
    using Page = BesselProcessor::Page;
    plugin.page = mode == "classic" || mode == "pitch" ? Page::classic : mode.startsWith ("library") ? Page::library : mode == "fx" ? Page::fx : mode == "gravity" ? Page::gravity : mode == "lab" ? Page::lab : Page::simple;

    // "lab": una scala del gamelan, un po' di STRETCH e i passi sul rapporto
    if (mode == "lab")
    {
        for (const auto& [id, v] : { std::pair { "tuning", 4.0f }, std::pair { "tuning_root", 2.0f }, std::pair { "drift", 0.3f }, std::pair { "stretch", 0.35f },
                                     std::pair { "shift", 18.0f }, std::pair { "steps_depth", 0.7f }, std::pair { "steps_target", 1.0f }, std::pair { "steps_glide", 0.3f } })
            BesselParams::set (plugin.state, id, v);

        const float pattern[] { 1.0f, -0.4f, 0.6f, -1.0f, 0.3f, 0.8f, -0.6f, 0.0f, 1.0f, -0.2f, 0.5f, -0.8f, 0.9f, 0.1f, -0.5f, 0.4f };

        for (int i = 0; i < 16; ++i)
            BesselParams::set (plugin.state, "step" + juce::String (i + 1), pattern[i]);
    }

    // "gravity": un suono con tanti pianeti, le orbite che respirano, SPARK
    if (mode == "gravity")
    {
        plugin.setCurrentProgram (0);

        for (int i = 0; i < plugin.getNumPrograms(); ++i)
            if (plugin.getProgramName (i) == "Night Choir")
                plugin.setCurrentProgram (i);

        for (const auto& [id, v] : { std::pair { "orbit_spread", 0.6f }, std::pair { "orbit_chaos", 0.2f }, std::pair { "orbit_pull", 0.6f },
                                     std::pair { "collisions", 1.0f }, std::pair { "slingshot", 1.0f }, std::pair { "orbit_speed", 0.0f } })
            BesselParams::set (plugin.state, id, v);
    }

    // "fx": la pagina FX con un po' di tutto acceso
    if (mode == "fx")
    {
        for (const auto& [id, v] : { std::pair { "era", 0.55f }, std::pair { "cartridge_rot", 0.12f }, std::pair { "key_click", 1.0f }, std::pair { "filter_mode", 2.0f },
                                     std::pair { "filter_cutoff", 1400.0f }, std::pair { "filter_reso", 0.45f }, std::pair { "filter_env", 0.35f },
                                     std::pair { "filter_key", 0.5f }, std::pair { "chorus_mode", 3.0f }, std::pair { "chorus_mix", 0.55f },
                                     std::pair { "delay_mix", 0.3f }, std::pair { "delay_feedback", 0.5f }, std::pair { "space_type", 2.0f },
                                     std::pair { "space_mix", 0.35f }, std::pair { "space_size", 0.6f } })
            BesselParams::set (plugin.state, id, v);
    }
    plugin.showsPitchEnvelope = mode == "pitch";

    // "library=bank:nome.syx": quella raccolta
    if (mode.startsWith ("library="))
        plugin.collection = mode.fromFirstOccurrenceOf ("=", false, false);

    // "library=generated": qualche suono generato e una mutazione
    if (mode == "library=generated")
    {
        for (const auto* style : { "PAD", "BELL", "BASS", "LAB" })
            plugin.generateSound (style, false);

        plugin.mutateSound (0.45f, false, false);
        plugin.generateStyle = "LAB";
    }

    if (mode == "pitch")
    {
        BesselParams::set (plugin.state, "pitch_r1", 99.0f);
        BesselParams::set (plugin.state, "pitch_l1", 72.0f);
        BesselParams::set (plugin.state, "pitch_r2", 55.0f);
    }

    if (mode == "morph")
    {
        plugin.loadInto (true, FactorySounds::find ("Night Choir")->patch, "Night Choir");
        BesselParams::set (plugin.state, "morph", 0.4f);
        BesselParams::set (plugin.state, "simple_harmonics", 6.0f);
        BesselParams::set (plugin.state, "simple_ratio_b", 2.0f);
        BesselParams::set (plugin.state, "morph_velocity", 0.3f);
    }

    plugin.selectedOperator = 2;
    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin.createEditor());
    auto* bessel = dynamic_cast<BesselEditor*> (editor.get());

    if (argc >= 4)
        editor->setSize (juce::String (argv[2]).getIntValue(), juce::String (argv[3]).getIntValue());

    juce::AudioBuffer<float> block (2, 512);

    for (int b = 0; b < 30; ++b)
    {
        juce::MidiBuffer midi;

        if (b == 0)
            for (int note : { 48, 55, 64 })
                midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);

        block.clear();
        plugin.processBlock (block, midi);

        if (b > 20 && bessel != nullptr)
            bessel->refreshNow();
    }

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds());
    const juce::File file (argv[1]);
    file.deleteFile();
    juce::FileOutputStream stream (file);
    juce::PNGImageFormat png;
    const auto ok = png.writeImageToStream (image, stream);
    editor = nullptr;
    return ok ? 0 : 1;
}
