#include "Fonts.h"
#include <BinaryData.h>

namespace cuereel::Fonts
{

namespace
{
    template <typename Loader>
    juce::Typeface::Ptr cached(Loader&& loadTypeface)
    {
        static juce::Typeface::Ptr typeface = loadTypeface();
        return typeface;
    }
}

juce::Typeface::Ptr regular()
{
    return cached([] { return juce::Typeface::createSystemTypefaceFor(BinaryData::PoppinsRegular_ttf,
                                                                        BinaryData::PoppinsRegular_ttfSize); });
}

juce::Typeface::Ptr medium()
{
    return cached([] { return juce::Typeface::createSystemTypefaceFor(BinaryData::PoppinsMedium_ttf,
                                                                        BinaryData::PoppinsMedium_ttfSize); });
}

juce::Typeface::Ptr semiBold()
{
    return cached([] { return juce::Typeface::createSystemTypefaceFor(BinaryData::PoppinsSemiBold_ttf,
                                                                        BinaryData::PoppinsSemiBold_ttfSize); });
}

juce::Typeface::Ptr bold()
{
    return cached([] { return juce::Typeface::createSystemTypefaceFor(BinaryData::PoppinsBold_ttf,
                                                                        BinaryData::PoppinsBold_ttfSize); });
}

} // namespace cuereel::Fonts
