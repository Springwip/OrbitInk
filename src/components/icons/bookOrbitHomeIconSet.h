#pragma once

// The BookOrbit Home's tile icons at the size this build's UI density draws them:
// 24 px, or 32 px on high-density panels (ORBITINK_UI_DENSITY_HIGH). Write
// HOME_ICON(trophy) for icon_home_trophy_24 / icon_home_trophy_32.
#include "AppCapabilities.h"

#if ORBITINK_UI_DENSITY_HIGH
#include "components/icons/bookOrbitHomeIcons32.h"
#define HOME_ICON(name) icon_home_##name##_32
#else
#include "components/icons/bookOrbitHomeIcons.h"
#define HOME_ICON(name) icon_home_##name##_24
#endif
