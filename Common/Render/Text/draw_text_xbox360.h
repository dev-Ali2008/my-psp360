#pragma once

#include "ppsspp_config.h"

namespace Draw {
	class DrawContext;
}

class TextDrawer;

// Creates the Xbox 360 RTL fallback text drawer, or returns nullptr if its bundled fonts are unavailable.
TextDrawer *CreateTextDrawerXbox360(Draw::DrawContext *draw);
