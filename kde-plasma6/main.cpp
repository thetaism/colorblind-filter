// SPDX-License-Identifier: GPL-2.0-or-later
#include "win11colorfilters.h"

namespace KWin
{

KWIN_EFFECT_FACTORY_SUPPORTED(Win11ColorFiltersEffect,
                              "metadata.json",
                              return Win11ColorFiltersEffect::supported();)

} // namespace KWin

#include "main.moc"
