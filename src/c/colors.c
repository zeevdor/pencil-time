#include "colors.h"

static const PencilColors GREEN_ON_LIGHT = { { { GColorMayGreenARGB8 }, { GColorIslamicGreenARGB8 }, { GColorIslamicGreenARGB8 } } };
static const PencilColors RED_ON_LIGHT = { { { GColorSunsetOrangeARGB8 }, { GColorRedARGB8 }, { GColorRedARGB8 } } };
static const PencilColors GREEN_ON_DARK = { { { GColorIslamicGreenARGB8 }, { GColorGreenARGB8 }, { GColorGreenARGB8 } } };
static const PencilColors RED_ON_DARK = { { { GColorRedARGB8 }, { GColorSunsetOrangeARGB8 }, { GColorSunsetOrangeARGB8 } } };
// Cold to hot. On the watch orange looks almost like red, so on light paper it is a brown amber.
static const PencilColors TEMPERATURE_COLORS[2][5] = {
    {   // On light paper
        { { { GColorBabyBlueEyesARGB8 }, { GColorLibertyARGB8 }, { GColorIndigoARGB8 } } },
        { { { GColorPictonBlueARGB8 }, { GColorBlueMoonARGB8 }, { GColorBlueMoonARGB8 } } },
        { { { GColorMintGreenARGB8 }, { GColorIslamicGreenARGB8 }, { GColorIslamicGreenARGB8 } } },
        { { { GColorRajahARGB8 }, { GColorWindsorTanARGB8 }, { GColorWindsorTanARGB8 } } },
        { { { GColorMelonARGB8 }, { GColorRedARGB8 }, { GColorRedARGB8 } } }
    },
    {   // On dark paper
        { { { GColorCobaltBlueARGB8 }, { GColorVeryLightBlueARGB8 }, { GColorVeryLightBlueARGB8 } } },
        { { { GColorTiffanyBlueARGB8 }, { GColorElectricBlueARGB8 }, { GColorElectricBlueARGB8 } } },
        { { { GColorIslamicGreenARGB8 }, { GColorGreenARGB8 }, { GColorGreenARGB8 } } },
        { { { GColorWindsorTanARGB8 }, { GColorChromeYellowARGB8 }, { GColorChromeYellowARGB8 } } },
        { { { GColorDarkCandyAppleRedARGB8 }, { GColorRedARGB8 }, { GColorRedARGB8 } } }
    }
};

static const PencilColors BLUE_ON_LIGHT = { { { GColorPictonBlueARGB8 }, { GColorCobaltBlueARGB8 }, { GColorCobaltBlueARGB8 } } };
static const PencilColors BLUE_ON_DARK = { { { GColorCobaltBlueARGB8 }, { GColorPictonBlueARGB8 }, { GColorPictonBlueARGB8 } } };

const ColorChoice COLORS[COLORS_COUNT] = {
    // Black on white
    { { GColorWhiteARGB8 }, { { { GColorLightGrayARGB8 }, { GColorDarkGrayARGB8 }, { GColorBlackARGB8 } } }, false, &RED_ON_LIGHT },
    // Blue on white
    { { GColorWhiteARGB8 }, { { { GColorBabyBlueEyesARGB8 }, { GColorLibertyARGB8 }, { GColorDukeBlueARGB8 } } }, false, &RED_ON_LIGHT },
    // Red on white
    { { GColorWhiteARGB8 }, { { { GColorMelonARGB8 }, { GColorSunsetOrangeARGB8 }, { GColorDarkCandyAppleRedARGB8 } } }, false, NULL },
    // Green on white
    { { GColorWhiteARGB8 }, { { { GColorMintGreenARGB8 }, { GColorMayGreenARGB8 }, { GColorDarkGreenARGB8 } } }, false, &RED_ON_LIGHT },
    // Black on light yellow
    { { GColorPastelYellowARGB8 }, { { { GColorBrassARGB8 }, { GColorArmyGreenARGB8 }, { GColorBlackARGB8 } } }, false, &RED_ON_LIGHT },
    // Dark blue on light yellow
    { { GColorPastelYellowARGB8 }, { { { GColorLibertyARGB8 }, { GColorDukeBlueARGB8 }, { GColorOxfordBlueARGB8 } } }, false, &RED_ON_LIGHT },
    // White on black
    { { GColorBlackARGB8 }, { { { GColorDarkGrayARGB8 }, { GColorLightGrayARGB8 }, { GColorWhiteARGB8 } } }, true, &RED_ON_DARK },
    // White on dark blue
    { { GColorOxfordBlueARGB8 }, { { { GColorLibertyARGB8 }, { GColorBabyBlueEyesARGB8 }, { GColorWhiteARGB8 } } }, true, &RED_ON_DARK }
};

const PencilColors *battery_colors(bool is_low, bool is_dark) {
    if (is_low) {
        return is_dark ? &RED_ON_DARK : &RED_ON_LIGHT;
    }
    return is_dark ? &GREEN_ON_DARK : &GREEN_ON_LIGHT;
}

const PencilColors *temperature_colors(int degrees, bool is_fahrenheit, bool is_dark) {
    static const int8_t LIMITS[2][4] = { { 5, 16, 25, 33 }, { 40, 61, 76, 91 } };     // Where the next color starts
    int band = 0;
    while (band < 4 && degrees >= LIMITS[is_fahrenheit][band]) {
        band++;
    }
    return &TEMPERATURE_COLORS[is_dark][band];
}

const PencilColors *steps_colors(bool is_dark) {
    return is_dark ? &BLUE_ON_DARK : &BLUE_ON_LIGHT;
}
