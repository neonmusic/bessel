#pragma once

#include "../plugin/BesselLibrary.h"
#include "../plugin/BesselProcessor.h"
#include "BesselLook.h"

// La pagina LIBRARY: tutti i suoni di BESSEL in un posto solo.
// - A sinistra le raccolte: FACTORY (tutti o per stile), MINE (i suoni salvati) e BANKS (i banchi .syx importati), con
//   IMPORT .SYX e la cartella.
// - Al centro i suoni della raccolta in schede, con la ricerca per nome. Un clic carica il suono (nel suono che si sta
//   modificando, A o B) e si sente subito sulla tastiera; il bordo blu è A, quello magenta è B.
// - A destra il suono scelto: com'è fatto, LOAD INTO A / B, salvarlo fra i miei, esportare la raccolta in .syx;
//   sotto GENERATE (uno stile o a caso) e MUTATE (a little, more, wild). I suoni generati e mutati in questa sessione
//   stanno nella raccolta "Generated sounds".
// Tasto destro su una scheda: caricare, salvare una copia, rinominare o cancellare (i miei); i .syx si possono anche
// trascinare sopra la finestra.
namespace LibraryUi
{
    using Pick = std::function<void (const BesselLibrary::Entry&, const juce::String& collectionId)>;

    // I menu dei suoni, uguali dappertutto: FACTORY per stile, MINE, BANKS (un sottomenu per banco)
    void addSoundMenus (juce::PopupMenu&, const juce::String& currentName, Pick);

    // GENERATE e MUTATE nei menu. Editing: il suono nuovo va in quello che si sta modificando (MUTATE cambia quello);
    // morphB: va in B ("Generate a sound into B", "B = a mutation of A")
    enum class Target { editing, morphB };
    void addGenerateMenus (juce::PopupMenu&, BesselProcessor&, Target, std::function<void()> done);

    // Quanto cambia MUTATE: a little, more, wild
    constexpr float mutateAmounts[] { 0.15f, 0.45f, 1.0f };

    // Il nome e lo stile per salvare un suono fra i miei (chiede se rimpiazzarne uno con lo stesso nome)
    void askToSave (juce::Component* parent, const juce::String& name, const juce::String& style,
                    std::function<void (const juce::String& name, const juce::String& style)>);

    class LibraryPage final : public juce::Component
    {
    public:
        explicit LibraryPage (BesselProcessor&);
        ~LibraryPage() override;

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;

        // Rilegge le raccolte (dopo un import, un salvataggio, quando si apre la pagina)
        void rescan();
        void showCollection (const juce::String& id);
        void refresh();

        // .syx e .bessel trascinati sulla finestra o scelti con IMPORT
        void importFiles (const juce::Array<juce::File>&);
        void chooseBanks();

        // Salva il suono che si sta modificando fra i miei
        void saveCurrent();

        // Dopo GENERATE o MUTATE (anche dai menu): la raccolta dei generati si aggiorna se è quella mostrata
        void soundsGenerated();

        std::function<void()> onSoundLoaded;
        std::function<void (juce::PopupMenu&)> addCommonItems;

    private:
        class CollectionList;
        class SoundGrid;

        struct Row
        {
            juce::String id, title;
            int count = 0;
            bool header = false;
        };

        BesselProcessor& processor;
        std::vector<Row> rows;
        BesselLibrary::Collection shown;
        std::vector<int> visible;  // i suoni che passano la ricerca (indici in shown.sounds)
        int selected = -1;         // in shown.sounds
        juce::String lastLook;

        std::unique_ptr<CollectionList> list;
        std::unique_ptr<SoundGrid> grid;
        juce::Viewport listView, gridView;
        juce::TextEditor search;
        juce::TextButton importButton { "IMPORT .SYX BANKS..." }, folderButton { "OPEN THE LIBRARY FOLDER" };
        juce::TextButton loadA { "LOAD INTO A" }, loadB { "LOAD INTO B" };
        juce::TextButton saveButton { "SAVE THE SOUND IN MINE..." }, exportButton { "EXPORT THIS LIST AS .SYX..." };
        juce::TextButton styleButton, generateButton { "GENERATE" };
        juce::TextButton mutateButtons[3] { juce::TextButton ("A LITTLE"), juce::TextButton ("MORE"), juce::TextButton ("WILD") };
        std::unique_ptr<juce::FileChooser> chooser;

        void filter();
        void updateButtons();
        void showStyleMenu();
        void select (int index, bool load);
        void load (int index, bool intoB);
        void showCardMenu (int index);
        void exportShown();
        void rename (const BesselLibrary::Entry&);
        void remove (const BesselLibrary::Entry&);
        void tell (const juce::String& title, const juce::String& message);
        const BesselLibrary::Entry* selectedEntry() const;
    };
}
