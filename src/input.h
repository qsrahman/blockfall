#pragma once

#include "input_mapping.h"

namespace blockfall {

// Platform adapter: samples raylib keyboard/mouse state into RawInput.
RawInput pollRawInput();

}  // namespace blockfall
