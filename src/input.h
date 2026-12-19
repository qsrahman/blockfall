#pragma once

#include "game_types.h"

namespace blockfall {

class InputMapper {
public:
    InputFrame poll();

private:
    bool leftDown_ = false;
    bool rightDown_ = false;
    bool rotateCwDown_ = false;
    bool rotateCcwDown_ = false;
    bool hardDropDown_ = false;
    bool holdDown_ = false;
    bool pauseDown_ = false;
    bool restartDown_ = false;
};

void clearPressedEdges(InputFrame& input);

}  // namespace blockfall
