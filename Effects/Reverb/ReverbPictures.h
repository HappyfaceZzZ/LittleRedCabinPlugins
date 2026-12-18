#pragma once

// Norrsken's mode pictures for the ModeColumn (Shimmer, Bloom, Cloud, Chorale, Swell,
// Echo): the artwork in Shared/Resources/modes (norrsken-*.svg), embedded in LrcBrand.
// Each picture sits on its own pale plate, so it reads on the day and the night window.

#include "../../Shared/UI/ModeColumn.h"
#include "LrcBrand.h"

namespace lrc::reverb::pictures
{
    using lrc::ui::ModeColumn;

    inline std::vector<ModeColumn::Mode> modes()
    {
        return { { "The tail climbs in octaves and glitters.",
                   ModeColumn::svgPicture (LrcBrand::norrskenshimmer_svg, LrcBrand::norrskenshimmer_svgSize) },
                 { "The reverb opens slowly after each note.",
                   ModeColumn::svgPicture (LrcBrand::norrskenbloom_svg, LrcBrand::norrskenbloom_svgSize) },
                 { "A soft, endless haze.",
                   ModeColumn::svgPicture (LrcBrand::norrskencloud_svg, LrcBrand::norrskencloud_svgSize) },
                 { "A faint choir of vowels in the room.",
                   ModeColumn::svgPicture (LrcBrand::norrskenchorale_svg, LrcBrand::norrskenchorale_svgSize) },
                 { "Notes fade in without their attack.",
                   ModeColumn::svgPicture (LrcBrand::norrskenswell_svg, LrcBrand::norrskenswell_svgSize) },
                 { "Tape echoes dissolving into space.",
                   ModeColumn::svgPicture (LrcBrand::norrskenecho_svg, LrcBrand::norrskenecho_svgSize) } };
    }
}
