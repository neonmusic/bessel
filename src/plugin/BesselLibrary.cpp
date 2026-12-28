#include "BesselLibrary.h"
#include "BesselParams.h"
#include "FactorySounds.h"

namespace BesselLibrary
{
    const juce::StringArray& styles()
    {
        static const juce::StringArray names { "E-PIANO", "KEYS", "BELL", "PLUCK", "BASS", "BRASS", "LEAD", "PAD", "METAL", "LAB" };
        return names;
    }

    juce::File folder()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("BESSEL");
    }

    juce::File soundsFolder() { return folder().getChildFile ("Sounds"); }
    juce::File banksFolder() { return folder().getChildFile ("Banks"); }
    juce::String extension() { return ".bessel"; }

    Collection factory (const juce::String& style)
    {
        Collection c;
        c.id = style.isEmpty() ? juce::String ("factory") : "factory:" + style;
        c.title = style.isEmpty() ? juce::String ("All factory sounds") : style;

        for (const auto& sound : FactorySounds::all())
            if (style.isEmpty() || sound.style == style)
                c.sounds.push_back ({ sound.name, sound.style, sound.patch, {}, (int) c.sounds.size() + 1 });

        return c;
    }

    Collection mine()
    {
        Collection c;
        c.id = "mine";
        c.title = "Mine";
        auto files = soundsFolder().findChildFiles (juce::File::findFiles, false, "*" + extension());
        files.sort();

        for (const auto& file : files)
            if (auto entry = loadFile (file))
            {
                entry->number = (int) c.sounds.size() + 1;
                c.sounds.push_back (std::move (*entry));
            }

        return c;
    }

    std::optional<Collection> loadBank (const juce::File& file)
    {
        juce::MemoryBlock data;

        if (file.getSize() > 4 * 1024 * 1024 || ! file.loadFileAsData (data))
            return std::nullopt;

        const auto voices = Fm::Syx::parse (static_cast<const uint8_t*> (data.getData()), data.getSize());

        if (voices.empty())
            return std::nullopt;

        Collection c;
        c.id = "bank:" + file.getFileName();
        c.title = file.getFileNameWithoutExtension();
        c.file = file;

        for (const auto& v : voices)
            c.sounds.push_back ({ juce::String (v.name), "BANK", v.patch, {}, (int) c.sounds.size() + 1 });

        return c;
    }

    std::vector<Collection> banks()
    {
        std::vector<Collection> list;
        auto files = banksFolder().findChildFiles (juce::File::findFiles, false, "*.syx;*.SYX");
        files.sort();

        for (const auto& file : files)
            if (auto bank = loadBank (file))
                list.push_back (std::move (*bank));

        return list;
    }

    std::optional<Collection> find (const juce::String& id)
    {
        if (id == "factory")
            return factory();

        if (id.startsWith ("factory:"))
            return factory (id.fromFirstOccurrenceOf (":", false, false));

        if (id == "mine")
            return mine();

        if (id.startsWith ("bank:"))
            return loadBank (banksFolder().getChildFile (id.fromFirstOccurrenceOf (":", false, false)));

        return std::nullopt;
    }

    // ---------------- MINE ----------------

    juce::ValueTree toTree (const Entry& entry)
    {
        juce::ValueTree tree ("BesselSound");
        tree.setProperty ("version", 1, nullptr);
        tree.setProperty ("name", entry.name, nullptr);
        tree.setProperty ("style", entry.style, nullptr);
        tree.appendChild (BesselParams::toTree (entry.patch, "Patch"), nullptr);
        return tree;
    }

    std::optional<Entry> fromTree (const juce::ValueTree& tree)
    {
        if (! tree.hasType ("BesselSound") || tree.getProperty ("name").toString().isEmpty())
            return std::nullopt;

        Entry entry;
        entry.name = tree.getProperty ("name").toString();
        entry.style = tree.getProperty ("style").toString();
        entry.patch = BesselParams::fromTree (tree.getChildWithName ("Patch"));
        return entry;
    }

    std::optional<Entry> loadFile (const juce::File& file)
    {
        const auto xml = juce::XmlDocument::parse (file);

        if (xml == nullptr)
            return std::nullopt;

        auto entry = fromTree (juce::ValueTree::fromXml (*xml));

        if (entry)
            entry->file = file;

        return entry;
    }

    bool saveFile (const Entry& entry, const juce::File& file)
    {
        const auto xml = toTree (entry).createXml();
        return xml != nullptr && file.getParentDirectory().createDirectory() && xml->writeTo (file);
    }

    juce::File fileFor (const juce::String& name)
    {
        return soundsFolder().getChildFile (juce::File::createLegalFileName (name.trim()) + extension());
    }

    juce::File saveMine (const Entry& entry)
    {
        const auto file = fileFor (entry.name);
        return saveFile (entry, file) ? file : juce::File();
    }

    // ---------------- BANKS ----------------

    juce::Result importBank (const juce::File& syx, juce::String& bankId)
    {
        const auto bank = loadBank (syx);

        if (! bank)
            return juce::Result::fail ("\"" + syx.getFileName() + "\" is not a bank of FM voices (a .syx file for six-operator FM synths)");

        if (! banksFolder().createDirectory())
            return juce::Result::fail ("Could not create the folder " + banksFolder().getFullPathName());

        // Già importato (lo stesso file): non si copia di nuovo
        auto target = banksFolder().getChildFile (juce::File::createLegalFileName (syx.getFileNameWithoutExtension()) + ".syx");

        if (syx.getParentDirectory() == banksFolder())
            target = syx;
        else if (target.existsAsFile() && ! target.hasIdenticalContentTo (syx))
            target = target.getNonexistentSibling (false);

        if (target != syx && ! target.existsAsFile() && ! syx.copyFileTo (target))
            return juce::Result::fail ("Could not copy the bank into " + banksFolder().getFullPathName());

        bankId = "bank:" + target.getFileName();
        return juce::Result::ok();
    }

    juce::Result exportBank (const std::vector<Entry>& entries, const juce::File& target)
    {
        std::vector<Fm::Syx::Voice> voices;

        for (const auto& e : entries)
        {
            if (voices.size() == 32)
                break;

            voices.push_back ({ e.name.substring (0, 10).toStdString(), e.patch });
        }

        const auto data = Fm::Syx::makeBank (voices);

        if (! target.replaceWithData (data.data(), data.size()))
            return juce::Result::fail ("Could not write " + target.getFullPathName());

        return juce::Result::ok();
    }
}
