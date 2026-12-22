#include "Skin.h"

#include "FontData.h"

const std::vector<Scheme>& Skin::schemes()
{
    static const std::vector<Scheme> all = [] {
        struct Row
        {
            const char* name;
            bool dark;
            juce::uint32 c[15];
        };
        static const Row rows[] {
#include "Schemes.inc"
        };
        std::vector<Scheme> s;
        for (const auto& [name, dark, c] : rows) s.push_back ({ name, dark, c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], c[8], c[9], c[10], c[11], c[12], c[13], c[14] });
        return s;
    }();
    return all;
}

juce::PropertiesFile::Options Skin::options()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "Septima";
    o.folderName = "Septima";
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    return o;
}

Skin::Skin()
{
    const juce::PropertiesFile file (options());
    const auto name = file.getValue ("scheme", "Midnight");
    for (std::size_t i = 0; i < schemes().size(); ++i)
        if (name == schemes()[i].name) index = int (i);
}

void Skin::choose (int i)
{
    index = juce::jlimit (0, int (schemes().size()) - 1, i);
    juce::PropertiesFile file (options());
    file.setValue ("scheme", get().name);
    file.saveIfNeeded();
}

juce::Font Skin::font (float size, int weight)
{
    static const auto light = juce::Typeface::createSystemTypefaceFor (FontData::OutfitLight_ttf, FontData::OutfitLight_ttfSize);
    static const auto regular = juce::Typeface::createSystemTypefaceFor (FontData::OutfitRegular_ttf, FontData::OutfitRegular_ttfSize);
    static const auto medium = juce::Typeface::createSystemTypefaceFor (FontData::OutfitMedium_ttf, FontData::OutfitMedium_ttfSize);
    return juce::Font (juce::FontOptions (weight < 350 ? light : weight < 450 ? regular : medium).withPointHeight (size));
}
