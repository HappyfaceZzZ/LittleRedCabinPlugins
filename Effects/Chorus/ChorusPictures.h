#pragma once

// Krusning's mode pictures for the ModeColumn (Classic, Ensemble, Dimension): the
// artwork in Shared/Resources/modes, embedded in LrcBrand.

#include "../../Shared/UI/ModeColumn.h"
#include "LrcBrand.h"

namespace lrc::chorus::pictures
{
    using lrc::ui::ModeColumn;

    inline std::vector<ModeColumn::Mode> modes()
    {
        return { { "Warm three-voice chorus.",
                   ModeColumn::svgPicture (LrcBrand::krusningclassic_svg, LrcBrand::krusningclassic_svgSize) },
                 { "The ensemble pedal: one lush, wobbling voice.",
                   ModeColumn::svgPicture (LrcBrand::krusningensemble_svg, LrcBrand::krusningensemble_svgSize) },
                 { "Wide and still. Combine the buttons below.",
                   ModeColumn::svgPicture (LrcBrand::krusningdimension_svg, LrcBrand::krusningdimension_svgSize) } };
    }
}
