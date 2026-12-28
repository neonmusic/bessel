#include "LibraryPage.h"
#include "../engine/FmGenerate.h"

using namespace BesselColours;

namespace LibraryUi
{
    namespace
    {
        // Dove stanno le tre colonne nella pagina (le cornici le disegna il pannello)
        const juce::Rectangle<int> collectionsArea { 0, 0, 280, 698 }, soundsArea { 296, 0, 650, 698 }, soundArea { 962, 0, 330, 698 };

        constexpr int rowHeight = 24, columns = 4, cardHeight = 44, cardGap = 8;

        juce::String twoDigits (int n) { return n < 10 ? "0" + juce::String (n) : juce::String (n); }

        // Quanti operatori si sentono o modulano davvero
        int operatorsUsed (const Fm::Patch& p)
        {
            int n = 0;

            for (const auto& op : p.op)
                n += op.on && op.level > 0.0f ? 1 : 0;

            return n;
        }

        bool pitchEnvelopeMoves (const Fm::Patch& p)
        {
            for (int i = 0; i < 4; ++i)
                if (std::abs (p.pitchLevels[i] - 50.0f) > 0.5f)
                    return true;

            return false;
        }

        bool isCarrier (const Fm::Patch& p, int k)
        {
            return p.algorithm == Fm::matrixAlgorithm ? p.out[k] > 0.0f : Fm::algorithm (p.algorithm).carrier[(size_t) k];
        }
    }

    void addSoundMenus (juce::PopupMenu& menu, const juce::String& currentName, Pick pick)
    {
        auto addCollection = [&currentName, &pick] (juce::PopupMenu& target, const BesselLibrary::Collection& c, bool numbered)
        {
            for (const auto& entry : c.sounds)
                target.addItem ((numbered ? twoDigits (entry.number) + "  " : juce::String()) + entry.name, true, entry.name == currentName,
                                [pick, entry, id = c.id] { pick (entry, id); });
        };

        for (const auto& style : BesselLibrary::styles())
        {
            const auto c = BesselLibrary::factory (style);

            if (c.sounds.empty())
                continue;

            juce::PopupMenu sub;
            addCollection (sub, c, false);
            menu.addSubMenu (style, sub);
        }

        menu.addItem ("Init", true, currentName == "Init", [pick] { pick ({ "Init", "INIT", Fm::initPatch() }, "factory"); });
        menu.addSeparator();

        const auto mine = BesselLibrary::mine();
        juce::PopupMenu mineMenu;
        addCollection (mineMenu, mine, false);

        if (mine.sounds.empty())
            mineMenu.addItem ("Nothing saved yet: LIBRARY, \"Save the sound in MINE\"", false, false, nullptr);

        menu.addSubMenu ("MINE", mineMenu);

        juce::PopupMenu banksMenu;

        for (const auto& bank : BesselLibrary::banks())
        {
            juce::PopupMenu sub;
            addCollection (sub, bank, true);
            banksMenu.addSubMenu (bank.title, sub);
        }

        if (banksMenu.getNumItems() == 0)
            banksMenu.addItem ("No banks yet: LIBRARY, \"Import .syx banks\"", false, false, nullptr);

        menu.addSubMenu ("BANKS (.syx)", banksMenu);
    }

    void addGenerateMenus (juce::PopupMenu& menu, BesselProcessor& processor, Target target, std::function<void()> done)
    {
        const auto intoB = target == Target::morphB || processor.isEditingB();
        juce::PopupMenu generate, mutate;
        generate.addItem ("Any style", [&processor, intoB, done] { processor.generateSound ({}, intoB); if (done) done(); });
        generate.addSeparator();

        for (const auto& style : BesselLibrary::styles())
            generate.addItem (style, [&processor, intoB, done, style] { processor.generateSound (style, intoB); if (done) done(); });

        const char* amounts[] { "A little", "More", "Wild" };

        for (int i = 0; i < 3; ++i)
            mutate.addItem (amounts[i], [&processor, target, intoB, done, i]
            {
                processor.mutateSound (mutateAmounts[i], target == Target::morphB ? false : intoB, intoB);

                if (done)
                    done();
            });

        if (target == Target::morphB)
        {
            menu.addSubMenu ("Generate a sound into B", generate);
            menu.addSubMenu ("B = a mutation of A", mutate);
        }
        else
        {
            menu.addSubMenu ("Generate a sound", generate);
            menu.addSubMenu ("Mutate the sound", mutate);
        }
    }

    void askToSave (juce::Component* parent, const juce::String& name, const juce::String& style,
                    std::function<void (const juce::String&, const juce::String&)> done)
    {
        auto* window = new juce::AlertWindow ("Save the sound in MINE",
                                              "Your sound, with its name and style. It goes in your folder of sounds, for every DAW on this computer.",
                                              juce::MessageBoxIconType::NoIcon, parent);
        window->addTextEditor ("name", name, "Name:");
        window->addComboBox ("style", BesselLibrary::styles(), "Style:");

        if (auto* box = window->getComboBoxComponent ("style"))
            box->setSelectedItemIndex (juce::jmax (0, BesselLibrary::styles().indexOf (style)), juce::dontSendNotification);

        window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        window->enterModalState (true, juce::ModalCallbackFunction::create ([parent, window, done] (int result)
        {
            const auto chosen = window->getTextEditorContents ("name").trim();
            const auto* box = window->getComboBoxComponent ("style");
            const auto chosenStyle = box != nullptr ? box->getText() : juce::String();

            if (result != 1 || chosen.isEmpty())
                return;

            if (! BesselLibrary::fileFor (chosen).existsAsFile())
            {
                done (chosen, chosenStyle);
                return;
            }

            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                              .withTitle ("Save the sound in MINE")
                                              .withMessage ("\"" + chosen + "\" is already one of yours. Replace it?")
                                              .withButton ("Replace", 1).withButton ("Cancel", 0)
                                              .withAssociatedComponent (parent),
                                          [done, chosen, chosenStyle] (int answer) { if (answer == 1) done (chosen, chosenStyle); });
        }), true);
    }

    // ============================== le raccolte ==============================
    class LibraryPage::CollectionList final : public juce::Component
    {
    public:
        explicit CollectionList (LibraryPage& p) : page (p) {}

        void paint (juce::Graphics& g) override
        {
            for (size_t i = 0; i < page.rows.size(); ++i)
            {
                const auto& row = page.rows[i];
                const juce::Rectangle<float> r (0.0f, (float) i * rowHeight, (float) getWidth(), (float) rowHeight);

                if (row.header)
                {
                    BesselDraw::text (g, row.title, 6.0f, r.getBottom() - 6.0f, 8.0f, violetLight, juce::Justification::left, 0.3f, true);
                    continue;
                }

                if (row.id.isEmpty())
                {
                    BesselDraw::text (g, row.title, 14.0f, r.getBottom() - 8.0f, 7.0f, textDim.withAlpha (0.7f), juce::Justification::left, 0.02f);
                    continue;
                }

                const auto on = row.id == page.shown.id;
                const auto playing = row.id == page.processor.collection;

                if (on)
                {
                    g.setColour (blue.withAlpha (0.14f));
                    g.fillRect (r.reduced (0.0f, 1.0f));
                    g.setColour (blue);
                    g.fillRect (r.getX(), r.getY() + 3.0f, 2.0f, r.getHeight() - 6.0f);
                }
                else if (r.contains (hover))
                {
                    g.setColour (raised);
                    g.fillRect (r.reduced (0.0f, 1.0f));
                }

                BesselDraw::text (g, row.title, 14.0f, r.getBottom() - 8.0f, 8.5f, on ? juce::Colour (0xfff4ecff) : text, juce::Justification::left, 0.03f);
                const auto count = row.id == "generated" ? (int) page.processor.generated.size() : row.count;
                BesselDraw::text (g, juce::String (count), r.getRight() - 8.0f, r.getBottom() - 8.0f, 7.5f, playing ? blue : textDim, juce::Justification::right, 0.05f);
            }
        }

        void mouseMove (const juce::MouseEvent& e) override { hover = e.position; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hover = { -1.0f, -1.0f }; repaint(); }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const auto i = (size_t) (e.y / rowHeight);

            if (i >= page.rows.size() || page.rows[i].header || page.rows[i].id.isEmpty())
            {
                if (e.mods.isPopupMenu())
                    page.mouseDown (e.getEventRelativeTo (&page));

                return;
            }

            const auto row = page.rows[i];
            page.showCollection (row.id);

            if (e.mods.isPopupMenu())
            {
                juce::PopupMenu menu;
                menu.addSectionHeader (row.title);
                menu.addItem ("Export this list as .syx...", [this] { page.exportShown(); });

                if (row.id.startsWith ("bank:"))
                {
                    const auto file = BesselLibrary::banksFolder().getChildFile (row.id.fromFirstOccurrenceOf (":", false, false));
                    menu.addItem ("Show the file", [file] { file.revealToUser(); });
                    menu.addItem ("Remove this bank (to the trash)", [this, file, title = row.title]
                    {
                        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                                          .withTitle ("Remove a bank")
                                                          .withMessage ("Move the bank \"" + title + "\" to the trash?")
                                                          .withButton ("Move to the trash", 1).withButton ("Cancel", 0)
                                                          .withAssociatedComponent (&page),
                                                      [this, file] (int answer)
                                                      {
                                                          if (answer == 1 && file.moveToTrash())
                                                          {
                                                              page.rescan();
                                                              page.showCollection ("factory");
                                                          }
                                                      });
                    });
                }

                menu.addSeparator();
                menu.addItem ("Import .syx banks...", [this] { page.chooseBanks(); });

                if (page.addCommonItems)
                {
                    menu.addSeparator();
                    page.addCommonItems (menu);
                }

                menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
            }
        }

    private:
        LibraryPage& page;
        juce::Point<float> hover { -1.0f, -1.0f };
    };

    // ============================== le schede dei suoni ==============================
    class LibraryPage::SoundGrid final : public juce::Component
    {
    public:
        explicit SoundGrid (LibraryPage& p) : page (p) {}

        int cardWidth() const { return (getWidth() - cardGap * (columns - 1)) / columns; }

        juce::Rectangle<int> card (int position) const
        {
            return { (position % columns) * (cardWidth() + cardGap), (position / columns) * (cardHeight + cardGap), cardWidth(), cardHeight };
        }

        int heightFor (int count) const { return std::max (1, (count + columns - 1) / columns) * (cardHeight + cardGap); }

        void paint (juce::Graphics& g) override
        {
            const auto& sounds = page.shown.sounds;
            const auto nameA = page.processor.nameOf (false), nameB = page.processor.hasSoundB() ? page.processor.nameOf (true) : juce::String();
            const auto sameCollection = page.shown.id == page.processor.collection;

            if (page.visible.empty())
            {
                BesselDraw::text (g, page.search.getText().isEmpty() ? (page.shown.id == "mine" ? "Nothing saved yet: \"Save the sound in MINE\" on the right"
                                                                     : page.shown.id == "generated" ? "Nothing generated yet: GENERATE on the right"
                                                                                                    : "No sounds here")
                                                                     : "No sound has \"" + page.search.getText() + "\" in its name",
                                  (float) getWidth() * 0.5f, 60.0f, 8.5f, textDim);
                return;
            }

            for (size_t position = 0; position < page.visible.size(); ++position)
            {
                const auto index = page.visible[position];
                const auto& entry = sounds[(size_t) index];
                const auto r = card ((int) position).toFloat();
                const auto isA = sameCollection && entry.name == nameA;
                const auto isB = entry.name == nameB && nameB.isNotEmpty();
                const auto chosen = index == page.selected;

                g.setColour (chosen ? juce::Colour (0xff2c2240) : raised);
                g.fillRect (r);

                if (r.contains (hover))
                {
                    g.setColour (juce::Colours::white.withAlpha (0.05f));
                    g.fillRect (r);
                }

                g.setColour (isA ? blue : isB ? magenta : chosen ? violetLight : line);
                g.drawRect (r, isA || isB ? 1.5f : 1.0f);

                if (isA || isB)
                {
                    g.setColour ((isA ? blue : magenta).withAlpha (0.12f));
                    g.fillRect (r.reduced (1.5f));
                    BesselDraw::text (g, isA && isB ? "A B" : isA ? "A" : "B", r.getRight() - 7.0f, r.getY() + 13.0f, 7.5f, isA ? blue : magenta,
                                      juce::Justification::right, 0.1f, true);
                }

                BesselDraw::text (g, twoDigits (entry.number), r.getX() + 8.0f, r.getY() + 14.0f, 7.0f, textDim, juce::Justification::left, 0.05f);
                g.setColour (text);
                g.setFont (BesselDraw::font (12.5f));
                g.drawFittedText (entry.name, r.reduced (8.0f, 0.0f).withTrimmedTop (16.0f).withHeight (16.0f).toNearestInt(), juce::Justification::left, 1, 0.8f);

                const auto algo = entry.patch.algorithm;
                const auto detail = (entry.style == "BANK" ? juce::String() : entry.style + juce::String::fromUTF8 (" · "))
                                    + (algo == Fm::matrixAlgorithm ? juce::String ("MATRIX") : algo < Fm::numClassic ? "ALG " + juce::String (algo + 1)
                                                                                                                       : "NEW " + juce::String (algo - Fm::numClassic + 1));
                BesselDraw::text (g, detail, r.getX() + 28.0f, r.getY() + 14.0f, 6.5f, violet.withAlpha (0.8f), juce::Justification::left, 0.08f);
            }
        }

        int indexAt (juce::Point<int> p) const
        {
            for (size_t position = 0; position < page.visible.size(); ++position)
                if (card ((int) position).contains (p))
                    return page.visible[position];

            return -1;
        }

        void mouseMove (const juce::MouseEvent& e) override { hover = e.position; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hover = { -1.0f, -1.0f }; repaint(); }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const auto index = indexAt (e.getPosition());

            if (index < 0)
            {
                if (e.mods.isPopupMenu())
                    page.mouseDown (e.getEventRelativeTo (&page));

                return;
            }

            if (e.mods.isPopupMenu())
            {
                page.select (index, false);
                page.showCardMenu (index);
                return;
            }

            page.select (index, true);
        }

    private:
        LibraryPage& page;
        juce::Point<float> hover { -1.0f, -1.0f };
    };

    // ============================== la pagina ==============================
    LibraryPage::LibraryPage (BesselProcessor& p) : processor (p)
    {
        list = std::make_unique<CollectionList> (*this);
        grid = std::make_unique<SoundGrid> (*this);

        listView.setViewedComponent (list.get(), false);
        listView.setScrollBarsShown (true, false);
        listView.setScrollBarThickness (8);
        addAndMakeVisible (listView);

        gridView.setViewedComponent (grid.get(), false);
        gridView.setScrollBarsShown (true, false);
        gridView.setScrollBarThickness (8);
        addAndMakeVisible (gridView);

        search.setTextToShowWhenEmpty ("search by name", textDim.withAlpha (0.7f));
        search.setFont (BesselDraw::font (13.0f));
        search.setColour (juce::TextEditor::backgroundColourId, display);
        search.setColour (juce::TextEditor::outlineColourId, line);
        search.setColour (juce::TextEditor::focusedOutlineColourId, blue);
        search.setColour (juce::TextEditor::textColourId, text);
        search.setIndents (8, 5);
        search.onTextChange = [this] { filter(); };
        search.onEscapeKey = [this] { search.clear(); filter(); };
        addAndMakeVisible (search);

        importButton.setTooltip ("Banks of voices for six-operator FM synths (.syx, 32 voices). They are copied into your BESSEL folder and stay in the list");
        importButton.onClick = [this] { chooseBanks(); };
        folderButton.setTooltip ("Your sounds (Sounds) and the imported banks (Banks)");
        folderButton.onClick = [] { BesselLibrary::folder().createDirectory(); BesselLibrary::folder().revealToUser(); };
        loadA.setTooltip ("This sound becomes A (the one you hear without MORPH)");
        loadA.onClick = [this] { load (selected, false); };
        loadB.setTooltip ("This sound becomes B: turn MORPH (SIMPLE page) to move from A to B");
        loadB.onClick = [this] { load (selected, true); };
        saveButton.setTooltip ("Save the sound you are editing (with every change) among your sounds");
        saveButton.onClick = [this] { saveCurrent(); };
        exportButton.setTooltip ("The sounds of this list (the first 32) as a bank for six-operator FM synths and Dexed");
        exportButton.onClick = [this] { exportShown(); };

        styleButton.setTooltip ("The style of the sounds GENERATE makes");
        styleButton.onClick = [this] { showStyleMenu(); };
        generateButton.setTooltip ("A new sound of this style, in the sound you are editing. Not good? Click again, or ◀ to go back");
        generateButton.onClick = [this]
        {
            processor.generateSound (processor.generateStyle, processor.isEditingB());
            soundsGenerated();
        };

        const char* mutateTips[] { "The sound you are editing, changed a little", "The sound you are editing, changed more",
                                   "The sound you are editing, changed a lot (even the ratios and the algorithm)" };

        for (int i = 0; i < 3; ++i)
        {
            mutateButtons[i].setTooltip (juce::String (mutateTips[i]) + ". ◀ goes back");
            mutateButtons[i].onClick = [this, i]
            {
                processor.mutateSound (mutateAmounts[i], processor.isEditingB(), processor.isEditingB());
                soundsGenerated();
            };
            addAndMakeVisible (mutateButtons[i]);
        }

        for (auto* b : { &importButton, &folderButton, &loadA, &loadB, &saveButton, &exportButton, &styleButton, &generateButton })
            addAndMakeVisible (b);

        rescan();
        showCollection (processor.collection);
    }

    LibraryPage::~LibraryPage() = default;

    void LibraryPage::resized()
    {
        listView.setBounds (12, 34, 256, 560);
        importButton.setBounds (12, 608, 256, 30);
        folderButton.setBounds (12, 646, 256, 30);

        search.setBounds (soundsArea.getRight() - 236, 20, 220, 26);
        gridView.setBounds (soundsArea.getX() + 16, 62, soundsArea.getWidth() - 32, 620);

        const auto x = soundArea.getX() + 16, w = soundArea.getWidth() - 32;
        loadA.setBounds (x, 338, w / 2 - 4, 32);
        loadB.setBounds (x + w / 2 + 4, 338, w / 2 - 4, 32);
        saveButton.setBounds (x, 450, w, 30);
        exportButton.setBounds (x, 488, w, 30);
        styleButton.setBounds (x, 556, w / 2 - 4, 30);
        generateButton.setBounds (x + w / 2 + 4, 556, w / 2 - 4, 30);

        for (int i = 0; i < 3; ++i)
            mutateButtons[i].setBounds (x + i * (w + 8) / 3, 616, (w - 16) / 3, 30);

        list->setSize (listView.getWidth() - 10, std::max (listView.getHeight(), (int) rows.size() * rowHeight));
        grid->setSize (gridView.getWidth() - 12, std::max (gridView.getHeight(), grid->heightFor ((int) visible.size())));
    }

    void LibraryPage::rescan()
    {
        rows.clear();
        rows.push_back ({ {}, "FACTORY", 0, true });
        rows.push_back ({ "factory", "All factory sounds", (int) BesselLibrary::factory().sounds.size() });

        for (const auto& style : BesselLibrary::styles())
        {
            const auto count = (int) BesselLibrary::factory (style).sounds.size();

            if (count > 0)
                rows.push_back ({ "factory:" + style, style, count });
        }

        rows.push_back ({ {}, "MINE", 0, true });
        rows.push_back ({ "mine", "My sounds", (int) BesselLibrary::mine().sounds.size() });
        rows.push_back ({ "generated", "Generated sounds", 0 }); // quanti: dal processore, cambia a ogni GENERATE
        rows.push_back ({ {}, "BANKS", 0, true });

        const auto banks = BesselLibrary::banks();

        for (const auto& bank : banks)
            rows.push_back ({ bank.id, bank.title, (int) bank.sounds.size() });

        if (banks.empty())
        {
            rows.push_back ({ {}, "No banks yet: IMPORT below,", 0 });
            rows.push_back ({ {}, "or drop .syx files on BESSEL", 0 });
        }

        resized();
        list->repaint();
    }

    void LibraryPage::showCollection (const juce::String& id)
    {
        auto found = BesselLibrary::find (id);

        if (id == "generated")
        {
            BesselLibrary::Collection c;
            c.id = id;
            c.title = "Generated sounds";
            c.sounds = processor.generated;
            found = std::move (c);
        }

        if (! found)
            found = BesselLibrary::factory();

        const auto same = found->id == shown.id;
        shown = std::move (*found);

        if (! same)
        {
            search.clear();
            gridView.setViewPosition (0, 0);
        }

        // Il suono che suona, se è in questa raccolta
        selected = -1;

        for (size_t i = 0; i < shown.sounds.size(); ++i)
            if (shown.id == processor.collection && shown.sounds[i].name == processor.nameOf (processor.isEditingB()))
                selected = (int) i;

        filter();
        updateButtons();
        list->repaint();
        repaint();
    }

    void LibraryPage::filter()
    {
        visible.clear();
        const auto words = search.getText().trim();

        for (size_t i = 0; i < shown.sounds.size(); ++i)
            if (words.isEmpty() || shown.sounds[i].name.containsIgnoreCase (words))
                visible.push_back ((int) i);

        resized();
        grid->repaint();
    }

    void LibraryPage::refresh()
    {
        const auto look = processor.nameOf (false) + "|" + processor.nameOf (true) + "|" + processor.collection + juce::String ((int) processor.hasSoundB())
                          + juce::String ((int) processor.isEditingB());

        if (look != lastLook)
        {
            lastLook = look;
            grid->repaint();
            list->repaint();
            repaint();
        }
    }

    const BesselLibrary::Entry* LibraryPage::selectedEntry() const
    {
        return juce::isPositiveAndBelow (selected, (int) shown.sounds.size()) ? &shown.sounds[(size_t) selected] : nullptr;
    }

    void LibraryPage::select (int index, bool andLoad)
    {
        selected = index;

        if (andLoad)
            load (index, processor.isEditingB());

        updateButtons();
        grid->repaint();
        repaint();
    }

    void LibraryPage::load (int index, bool intoB)
    {
        if (! juce::isPositiveAndBelow (index, (int) shown.sounds.size()))
            return;

        const auto& entry = shown.sounds[(size_t) index];
        processor.loadInto (intoB, entry.patch, entry.name);

        if (intoB == processor.isEditingB())
            processor.collection = shown.id;

        if (onSoundLoaded)
            onSoundLoaded();

        refresh();
    }

    void LibraryPage::showCardMenu (int index)
    {
        const auto entry = shown.sounds[(size_t) index];
        juce::PopupMenu menu;
        menu.addSectionHeader (entry.name);
        menu.addItem ("Load into A", [this, index] { load (index, false); });
        menu.addItem ("Load into B (for MORPH)", [this, index] { load (index, true); });
        menu.addSeparator();

        if (shown.id == "mine")
        {
            menu.addItem ("Rename...", [this, entry] { rename (entry); });
            menu.addItem ("Delete (to the trash)", [this, entry] { remove (entry); });
            menu.addItem ("Show the file", [entry] { entry.file.revealToUser(); });
        }
        else
        {
            menu.addItem ("Save a copy in MINE...", [this, entry]
            {
                askToSave (this, entry.name, entry.style == "BANK" ? juce::String() : entry.style, [this, entry] (const juce::String& name, const juce::String& style)
                {
                    auto copy = entry;
                    copy.name = name;
                    copy.style = style;

                    if (BesselLibrary::saveMine (copy) == juce::File())
                        tell ("Save the sound in MINE", "Could not write in " + BesselLibrary::soundsFolder().getFullPathName());

                    rescan();
                });
            });
        }

        menu.addItem ("Export this list as .syx...", [this] { exportShown(); });

        if (addCommonItems)
        {
            menu.addSeparator();
            addCommonItems (menu);
        }

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (grid.get()).withMousePosition());
    }

    void LibraryPage::saveCurrent()
    {
        const auto editingB = processor.isEditingB();
        auto name = processor.nameOf (editingB);

        if (name == "Init" || name.isEmpty())
            name = "My sound";

        juce::String style;

        for (const auto& s : FactorySounds::all())
            if (s.name == name)
                style = s.style;

        askToSave (this, name, style, [this, editingB] (const juce::String& chosen, const juce::String& chosenStyle)
        {
            BesselLibrary::Entry entry { chosen, chosenStyle, processor.soundOf (editingB) };

            if (BesselLibrary::saveMine (entry) == juce::File())
            {
                tell ("Save the sound in MINE", "Could not write in " + BesselLibrary::soundsFolder().getFullPathName());
                return;
            }

            // Adesso il suono è uno dei miei, col suo nome
            (editingB ? processor.soundNameB : processor.soundName) = chosen;
            processor.edited = false;

            if (! editingB)
                processor.collection = "mine";

            rescan();
            showCollection ("mine");

            if (onSoundLoaded)
                onSoundLoaded();
        });
    }

    void LibraryPage::rename (const BesselLibrary::Entry& entry)
    {
        askToSave (this, entry.name, entry.style, [this, entry] (const juce::String& name, const juce::String& style)
        {
            auto copy = entry;
            copy.name = name;
            copy.style = style;

            if (BesselLibrary::saveMine (copy) == juce::File())
            {
                tell ("Rename", "Could not write in " + BesselLibrary::soundsFolder().getFullPathName());
                return;
            }

            if (BesselLibrary::fileFor (name) != entry.file)
                entry.file.moveToTrash();

            if (processor.collection == "mine" && processor.soundName == entry.name)
                processor.soundName = name;

            rescan();
            showCollection ("mine");
        });
    }

    void LibraryPage::remove (const BesselLibrary::Entry& entry)
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                          .withTitle ("Delete a sound")
                                          .withMessage ("Move \"" + entry.name + "\" to the trash?")
                                          .withButton ("Move to the trash", 1).withButton ("Cancel", 0)
                                          .withAssociatedComponent (this),
                                      [this, file = entry.file] (int answer)
                                      {
                                          if (answer == 1)
                                          {
                                              file.moveToTrash();
                                              rescan();
                                              showCollection ("mine");
                                          }
                                      });
    }

    void LibraryPage::tell (const juce::String& title, const juce::String& message)
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::InfoIcon).withTitle (title).withMessage (message)
                                          .withButton ("OK", 1).withAssociatedComponent (this),
                                      nullptr);
    }

    void LibraryPage::chooseBanks()
    {
        chooser = std::make_unique<juce::FileChooser> ("Import banks of FM voices (.syx)", juce::File::getSpecialLocation (juce::File::userHomeDirectory), "*.syx;*.SYX;*.bessel");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                              [this] (const juce::FileChooser& c) { importFiles (c.getResults()); });
    }

    void LibraryPage::importFiles (const juce::Array<juce::File>& files)
    {
        juce::StringArray problems;
        juce::String lastId;
        int banks = 0, sounds = 0;

        for (const auto& file : files)
        {
            if (file.hasFileExtension (BesselLibrary::extension()))
            {
                // Un suono di BESSEL (da un altro computer): fra i miei
                if (auto entry = BesselLibrary::loadFile (file))
                {
                    if (BesselLibrary::saveMine (*entry) != juce::File())
                    {
                        ++sounds;
                        lastId = "mine";
                        continue;
                    }
                }

                problems.add (file.getFileName() + ": not a BESSEL sound");
                continue;
            }

            juce::String id;
            const auto result = BesselLibrary::importBank (file, id);

            if (result.wasOk())
            {
                ++banks;
                lastId = id;
            }
            else
            {
                problems.add (result.getErrorMessage());
            }
        }

        rescan();

        if (lastId.isNotEmpty())
            showCollection (lastId);

        if (! problems.isEmpty())
            tell ("Import", (banks + sounds > 0 ? "Imported: " + juce::String (banks) + " banks, " + juce::String (sounds) + " sounds.\n\n" : juce::String())
                                + problems.joinIntoString ("\n"));
    }

    void LibraryPage::exportShown()
    {
        if (shown.sounds.empty())
            return;

        // Avvisa prima di quello che un DX7 non sa fare
        juce::StringArray lost;

        for (size_t i = 0; i < std::min<size_t> (32, shown.sounds.size()); ++i)
        {
            const auto what = Fm::Syx::whatGetsLost (shown.sounds[i].patch);

            if (! what.empty())
                lost.add (shown.sounds[i].name + ": " + juce::String (what));
        }

        auto go = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Export as a bank of FM voices (.syx)",
                                                           juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                               .getChildFile (juce::File::createLegalFileName (shown.title) + ".syx"),
                                                           "*.syx");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this] (const juce::FileChooser& c)
                                  {
                                      auto file = c.getResult();

                                      if (file == juce::File())
                                          return;

                                      file = file.withFileExtension (".syx");
                                      const auto result = BesselLibrary::exportBank (shown.sounds, file);
                                      tell ("Export", result.wasOk() ? "Saved " + file.getFullPathName() : result.getErrorMessage());
                                  });
        };

        const auto count = (int) shown.sounds.size();
        juce::String message = "A bank holds 32 voices" + juce::String (count > 32 ? ": the first 32 of these " + juce::String (count) + " go in." : ".");

        if (! lost.isEmpty())
        {
            message << "\n\nSix-operator FM synths cannot play everything BESSEL does. These sounds lose something:\n"
                    << lost.joinIntoString ("\n", 0, 12) << (lost.size() > 12 ? "\n..." : "");
        }

        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                          .withTitle ("Export as .syx").withMessage (message)
                                          .withButton ("Export", 1).withButton ("Cancel", 0).withAssociatedComponent (this),
                                      [go] (int answer) { if (answer == 1) go(); });
    }

    void LibraryPage::mouseDown (const juce::MouseEvent& e)
    {
        if (! e.mods.isPopupMenu())
            return;

        juce::PopupMenu menu;
        menu.addItem ("Save the sound in MINE...", [this] { saveCurrent(); });
        menu.addItem ("Import .syx banks...", [this] { chooseBanks(); });
        menu.addItem ("Export this list as .syx...", [this] { exportShown(); });
        menu.addItem ("Open the library folder", [] { BesselLibrary::folder().createDirectory(); BesselLibrary::folder().revealToUser(); });

        if (addCommonItems)
        {
            menu.addSeparator();
            addCommonItems (menu);
        }

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
    }

    void LibraryPage::paint (juce::Graphics& g)
    {
        // La raccolta: il titolo e quanti suoni
        const auto sx = (float) soundsArea.getX() + 16.0f;
        BesselDraw::text (g, shown.title.toUpperCase(), sx, 40.0f, 12.0f, text, juce::Justification::left, 0.12f, true);
        BesselDraw::text (g, juce::String (visible.size()) + (visible.size() == 1 ? " sound" : " sounds")
                             + (shown.id.startsWith ("bank:") ? juce::String::fromUTF8 (" · bank .syx") : juce::String()),
                          sx, 54.0f, 7.0f, textDim, juce::Justification::left, 0.08f);

        // Il suono scelto
        const auto x = (float) soundArea.getX() + 16.0f, w = (float) soundArea.getWidth() - 32.0f;
        const auto* entry = selectedEntry();

        if (entry == nullptr)
        {
            BesselDraw::text (g, "Click a sound to hear it", x + w * 0.5f, 120.0f, 9.0f, textDim);
            BesselDraw::text (g, "(it goes into the sound you are editing)", x + w * 0.5f, 138.0f, 7.5f, textDim.withAlpha (0.7f));
        }
        else
        {
            const auto& p = entry->patch;
            BesselDraw::text (g, shown.title.toUpperCase() + juce::String::fromUTF8 (" · ") + twoDigits (entry->number), x, 44.0f, 7.0f, violet, juce::Justification::left, 0.2f);
            g.setColour (juce::Colour (0xfff4ecff));
            g.setFont (BesselDraw::font (21.0f));
            g.drawFittedText (entry->name, juce::Rectangle<float> (x, 52.0f, w, 28.0f).toNearestInt(), juce::Justification::left, 1, 0.8f);

            if (entry->style != "BANK" && entry->style.isNotEmpty())
                BesselDraw::text (g, entry->style, x, 94.0f, 7.5f, textDim, juce::Justification::left, 0.25f);

            // Com'è fatto
            const juce::Rectangle<float> info (x, 106.0f, w, 136.0f);
            BesselDraw::display (g, info, blue);
            const juce::String lines[] {
                juce::String::fromUTF8 (Fm::algorithmName (p.algorithm).c_str()),
                juce::String (operatorsUsed (p)) + " operators" + (p.mono ? juce::String::fromUTF8 (" · MONO") : juce::String()),
                pitchEnvelopeMoves (p) ? juce::String ("pitch envelope moves") : juce::String ("pitch envelope flat"),
                "LFO " + BesselParams::lfoWaveNames()[(int) p.lfoWave].toLowerCase() + ", speed " + juce::String (juce::roundToInt (p.lfoSpeed))
                    + (p.lfoPitchDepth > 0.0f || p.lfoAmpDepth > 0.0f ? juce::String (", in use") : juce::String()),
                p.transpose == 0 ? juce::String ("no transpose") : "transpose " + juce::String (p.transpose > 0 ? "+" : "") + juce::String (p.transpose) + " st",
            };

            for (int i = 0; i < 5; ++i)
                BesselDraw::text (g, lines[i], info.getX() + 12.0f, info.getY() + 24.0f + (float) i * 23.0f, i == 0 ? 8.5f : 7.5f, i == 0 ? blue : text,
                                  juce::Justification::left, 0.04f);

            // Gli otto operatori: quanto è alto il livello (blu = portante)
            BesselDraw::text (g, "OPERATORS", x, 266.0f, 7.0f, textDim, juce::Justification::left, 0.25f);
            const auto barWidth = (w - 7.0f * 6.0f) / 8.0f;

            for (int k = 0; k < Fm::numOperators; ++k)
            {
                const auto& op = p.op[k];
                const juce::Rectangle<float> slot (x + (float) k * (barWidth + 6.0f), 276.0f, barWidth, 40.0f);
                g.setColour (display);
                g.fillRect (slot);
                g.setColour (lineSoft);
                g.drawRect (slot, 1.0f);
                const auto level = op.on ? op.level / 99.0f : 0.0f;
                const auto c = isCarrier (p, k) ? blue : operatorColours[k];
                g.setColour (c.withAlpha (0.85f));
                g.fillRect (slot.reduced (3.0f).withTrimmedTop ((slot.getHeight() - 6.0f) * (1.0f - level)));
                BesselDraw::text (g, juce::String (k + 1), slot.getCentreX(), slot.getBottom() + 11.0f, 7.0f, level > 0.0f ? text : textDim.withAlpha (0.5f));
            }
        }

        BesselDraw::text (g, "click = the sound you are editing", x + w * 0.5f, 388.0f, 7.0f, textDim);
        BesselDraw::text (g, juce::String::fromUTF8 ("A = blue frame · B = magenta frame"), x + w * 0.5f, 402.0f, 7.0f, textDim);

        g.setColour (lineSoft);
        g.drawHorizontalLine (428, x, x + w);
        BesselDraw::text (g, "YOUR SOUNDS", x, 442.0f, 7.0f, violetLight, juce::Justification::left, 0.25f);

        g.setColour (lineSoft);
        g.drawHorizontalLine (530, x, x + w);
        BesselDraw::text (g, "GENERATE", x, 546.0f, 7.0f, magenta, juce::Justification::left, 0.25f);
        BesselDraw::text (g, "a new sound in the style", x + w, 546.0f, 6.5f, textDim, juce::Justification::right, 0.05f);
        BesselDraw::text (g, "MUTATE", x, 606.0f, 7.0f, magenta, juce::Justification::left, 0.25f);
        BesselDraw::text (g, juce::String::fromUTF8 ("the sound you are editing · ◀ goes back"), x + w, 606.0f, 6.5f, textDim, juce::Justification::right, 0.05f);

        BesselDraw::text (g, "Drop .syx banks anywhere on BESSEL to add them to BANKS", x + w * 0.5f, 676.0f, 6.5f, textDim);
    }

    void LibraryPage::soundsGenerated()
    {
        if (shown.id == "generated" || processor.collection == "generated")
        {
            showCollection ("generated");
            selected = (int) shown.sounds.size() - 1;
        }

        updateButtons();
        list->repaint();
        grid->repaint();
        repaint();

        if (onSoundLoaded)
            onSoundLoaded();
    }

    void LibraryPage::showStyleMenu()
    {
        juce::PopupMenu menu;
        menu.addItem ("Any style", true, processor.generateStyle.isEmpty(), [this] { processor.generateStyle = {}; updateButtons(); });
        menu.addSeparator();

        for (const auto& style : BesselLibrary::styles())
            menu.addItem (style, true, processor.generateStyle == style, [this, style] { processor.generateStyle = style; updateButtons(); });

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&styleButton));
    }

    void LibraryPage::updateButtons()
    {
        styleButton.setButtonText ((processor.generateStyle.isEmpty() ? juce::String ("ANY STYLE") : processor.generateStyle) + juce::String::fromUTF8 ("  ▾"));
        loadA.setEnabled (selectedEntry() != nullptr);
        loadB.setEnabled (selectedEntry() != nullptr);
        exportButton.setEnabled (! shown.sounds.empty());
    }
}
