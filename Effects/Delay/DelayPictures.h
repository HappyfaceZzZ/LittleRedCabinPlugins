#pragma once

// Eko's mode pictures for the ModeColumn (Tape, Digital, Diffuse): the artwork in
// Shared/Resources/modes, embedded in LrcBrand.

#include "../../Shared/UI/ModeColumn.h"
#include "LrcBrand.h"

namespace lrc::delay::pictures
{
    using lrc::ui::ModeColumn;

    inline std::vector<ModeColumn::Mode> modes()
    {
        return { { "Warm repeats that bend in pitch.",
                   ModeColumn::svgPicture (LrcBrand::ekotape_svg, LrcBrand::ekotape_svgSize) },
                 { "Clean, exact repeats.",
                   ModeColumn::svgPicture (LrcBrand::ekodigital_svg, LrcBrand::ekodigital_svgSize) },
                 { "Each repeat melts into a room.",
                   ModeColumn::svgPicture (LrcBrand::ekodiffuse_svg, LrcBrand::ekodiffuse_svgSize) } };
    }
}
