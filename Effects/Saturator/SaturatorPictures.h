#pragma once

// Brasa's mode pictures for the ModeColumn (Tape, Tube, Iron, Clip, Phone, Saw): the
// artwork in Shared/Resources/modes (brasa-*.svg), embedded in LrcBrand.

#include "../../Shared/UI/ModeColumn.h"
#include "LrcBrand.h"

namespace lrc::saturator::pictures
{
    using lrc::ui::ModeColumn;

    inline std::vector<ModeColumn::Mode> modes()
    {
        return { { "Soft and round. Tames the top.",
                   ModeColumn::svgPicture (LrcBrand::brasatape_svg, LrcBrand::brasatape_svgSize) },
                 { "Warm even harmonics. Breathes after loud parts.",
                   ModeColumn::svgPicture (LrcBrand::brasatube_svg, LrcBrand::brasatube_svgSize) },
                 { "A transformer. The low end saturates first.",
                   ModeColumn::svgPicture (LrcBrand::brasairon_svg, LrcBrand::brasairon_svgSize) },
                 { "Straight clipping. Holds back the peaks.",
                   ModeColumn::svgPicture (LrcBrand::brasaclip_svg, LrcBrand::brasaclip_svgSize) },
                 { "A 1960s desk phone. Narrow and gritty.",
                   ModeColumn::svgPicture (LrcBrand::brasaphone_svg, LrcBrand::brasaphone_svgSize) },
                 { "Swedish chainsaw fuzz. Loud lows and highs.",
                   ModeColumn::svgPicture (LrcBrand::brasasaw_svg, LrcBrand::brasasaw_svgSize) } };
    }
}
