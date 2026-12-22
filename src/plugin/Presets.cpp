#include "Presets.h"

#include "BankData.h"

juce::String algorithmId (reverb::Algorithm a) { return a == reverb::Algorithm::v1 ? "v1" : a == reverb::Algorithm::v2 ? "v2" : "nonlinear"; }
juce::String algorithmLabel (reverb::Algorithm a) { return a == reverb::Algorithm::v1 ? "V1" : a == reverb::Algorithm::v2 ? "V2" : "NonLin"; }
reverb::Algorithm algorithmFrom (const juce::String& id) { return id == "v2" ? reverb::Algorithm::v2 : id == "nonlinear" ? reverb::Algorithm::nonlinear : reverb::Algorithm::v1; }

juce::File PresetBank::folder() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Septima"); }

PresetBank::PresetBank()
{
    add (juce::String::fromUTF8 (BankData::factory_tsv, BankData::factory_tsvSize), false);
    add (file().loadFileAsString(), true);
}

void PresetBank::add (const juce::String& table, bool user)
{
    for (const auto& line : juce::StringArray::fromLines (table))
    {
        const auto f = juce::StringArray::fromTokens (line, "\t", "");
        if (f.size() < 3 + param::ddb + 1 || f[0] == "section") continue;
        Preset p;
        p.section = user ? juce::String (kUser) : f[0];
        p.name = f[1];
        p.algorithm = algorithmFrom (f[2]);
        p.user = user;
        for (int i = 0; i < param::kPresetValues; ++i) p.values[std::size_t (i)] = 3 + i < f.size() ? juce::jlimit (param::spec (i).lo, param::spec (i).hi, f[3 + i].getDoubleValue()) : param::spec (i).initial;
        presets.push_back (std::move (p));
    }
}

int PresetBank::find (const juce::String& section, const juce::String& name) const
{
    for (std::size_t i = 0; i < presets.size(); ++i)
        if (presets[i].section == section && presets[i].name == name) return int (i);
    return -1;
}

bool PresetBank::write() const
{
    juce::String t;
    for (const auto& p : presets)
    {
        if (! p.user) continue;
        t << p.section << "\t" << p.name << "\t" << algorithmId (p.algorithm);
        for (const double v : p.values) t << "\t" << juce::String (v, 6);
        t << "\n";
    }
    return folder().createDirectory().wasOk() && file().replaceWithText (t);
}

juce::String PresetBank::save (Preset p)
{
    p.name = p.name.replaceCharacters ("\t\r\n", "   ").trim().substring (0, 60);
    if (p.name.isEmpty()) return "Type a name first";
    p.section = kUser;
    p.user = true;
    const auto before = presets;
    const int at = find (kUser, p.name);
    if (at >= 0) presets[std::size_t (at)] = p;
    else presets.push_back (p);
    if (write()) return {};
    presets = before;
    return "Could not write to " + folder().getFullPathName();
}

juce::String PresetBank::remove (int i)
{
    if (i < 0 || i >= int (presets.size()) || ! presets[std::size_t (i)].user) return {};
    const auto before = presets;
    presets.erase (presets.begin() + i);
    if (write()) return {};
    presets = before;
    return "Could not write to " + folder().getFullPathName();
}
