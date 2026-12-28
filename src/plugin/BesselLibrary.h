#pragma once

#include "../engine/SyxBank.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <optional>

// La LIBRARY di BESSEL: dove stanno i suoni, divisi in raccolte.
// - FACTORY: i suoni di fabbrica (scritti nel plugin), tutti insieme o per stile.
// - MINE: quelli salvati da chi suona, un file .bessel per suono nella cartella dell'utente
//   (~/.config/BESSEL/Sounds su Linux, AppData\Roaming\BESSEL\Sounds su Windows), comune a tutte le DAW.
// - BANKS: i banchi .syx importati. Il file viene copiato in ~/.config/BESSEL/Banks, così resta lì anche se l'originale
//   sparisce, e ogni DAW lo trova.
// Ogni raccolta ha un id: "factory", "factory:BASS", "mine", "bank:nome del file.syx".
namespace BesselLibrary
{
    struct Entry
    {
        juce::String name, style;
        Fm::Patch patch;
        juce::File file;   // MINE: il file .bessel
        int number = 0;    // la posizione nella raccolta, da 1
    };

    struct Collection
    {
        juce::String id, title;
        std::vector<Entry> sounds;
        juce::File file;   // BANKS: il file .syx
    };

    // Gli stili dei suoni (FACTORY e MINE), nell'ordine dei menu
    const juce::StringArray& styles();

    juce::File folder();
    juce::File soundsFolder();
    juce::File banksFolder();
    juce::String extension(); // ".bessel"

    Collection factory (const juce::String& style = {});
    Collection mine();
    std::vector<Collection> banks();
    std::optional<Collection> loadBank (const juce::File&);
    std::optional<Collection> find (const juce::String& id);

    // --- MINE ---
    juce::ValueTree toTree (const Entry&);
    std::optional<Entry> fromTree (const juce::ValueTree&);
    std::optional<Entry> loadFile (const juce::File&);
    bool saveFile (const Entry&, const juce::File&);
    juce::File fileFor (const juce::String& name);  // dove andrebbe un suono con quel nome
    juce::File saveMine (const Entry&);             // il file scritto (vuoto se non è riuscito); stesso nome: lo rimpiazza

    // --- BANKS ---
    // Legge il .syx, controlla che ci siano voci e lo copia fra i banchi; bankId diventa l'id della raccolta nuova
    juce::Result importBank (const juce::File& syx, juce::String& bankId);

    // Un banco da 32 voci per i synth FM a sei operatori (e per Dexed): solo quello che sanno fare
    juce::Result exportBank (const std::vector<Entry>&, const juce::File& target);
}
