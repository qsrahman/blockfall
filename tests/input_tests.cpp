#include "input_mapping.h"
#include "test_support.h"

#include <iostream>

namespace {

using blockfall::InputMapper;
using blockfall::MappedInput;
using blockfall::RawInput;
using blockfall::test::counts;

MappedInput poll(InputMapper& mapper, const RawInput& raw, double dt = 1.0 / 60.0) {
    return mapper.poll(raw, dt);
}

void test_gameplay_key_mapping_and_edges() {
    InputMapper mapper;
    RawInput raw{};

    MappedInput mapped = poll(mapper, raw);
    BF_TEST(!mapped.gameplay.moveLeftPressed);
    BF_TEST(!mapped.gameplay.moveRightPressed);
    BF_TEST(!mapped.gameplay.softDropHeld);
    BF_TEST(!mapped.gameplay.rotateCwPressed);
    BF_TEST(!mapped.gameplay.rotateCcwPressed);
    BF_TEST(!mapped.gameplay.hardDropPressed);
    BF_TEST(!mapped.gameplay.holdPressed);
    BF_TEST(!mapped.gameplay.pausePressed);
    BF_TEST(!mapped.ui.up);
    BF_TEST(!mapped.ui.confirm);
    BF_TEST(!mapped.ui.back);

    raw.arrowLeft = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.gameplay.moveLeftPressed);
    BF_TEST(mapped.gameplay.moveLeftHeld);
    BF_TEST(mapped.ui.left);
    mapped = poll(mapper, raw);
    BF_TEST(!mapped.gameplay.moveLeftPressed);
    BF_TEST(mapped.gameplay.moveLeftHeld);
    BF_TEST(!mapped.ui.left);
    // Releasing and pressing an alternate binding is a fresh press.
    raw = RawInput{};
    poll(mapper, raw);
    raw.keyA = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.gameplay.moveLeftPressed);
    BF_TEST(mapped.gameplay.moveLeftHeld);

    raw = RawInput{};
    poll(mapper, raw);
    raw.keyD = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.gameplay.moveRightPressed);
    BF_TEST(mapped.gameplay.moveRightHeld);
    raw = RawInput{};
    poll(mapper, raw);
    raw.arrowRight = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.gameplay.moveRightPressed);

    raw = RawInput{};
    raw.arrowDown = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.gameplay.softDropHeld);
    BF_TEST(mapped.ui.down);
    raw = RawInput{};
    poll(mapper, raw);
    raw.keyS = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.gameplay.softDropHeld);
    BF_TEST(mapped.ui.down);

    raw = RawInput{};
    raw.arrowUp = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.gameplay.rotateCwPressed);
    BF_TEST(mapped.ui.up);
    raw = RawInput{};
    poll(mapper, raw);
    raw.keyX = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.gameplay.rotateCwPressed);
    BF_TEST(!mapped.ui.up);
    raw = RawInput{};
    raw.keyW = true;
    mapped = poll(mapper, raw);
    BF_TEST(!mapped.gameplay.rotateCwPressed);
    BF_TEST(mapped.ui.up);

    raw = RawInput{};
    raw.keyZ = true;
    raw.keySpace = true;
    raw.keyC = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.gameplay.rotateCcwPressed);
    BF_TEST(mapped.gameplay.hardDropPressed);
    BF_TEST(mapped.gameplay.holdPressed);
    mapped = poll(mapper, raw);
    BF_TEST(!mapped.gameplay.rotateCcwPressed);
    BF_TEST(!mapped.gameplay.hardDropPressed);
    BF_TEST(!mapped.gameplay.holdPressed);
    raw = RawInput{};
    poll(mapper, raw);
    raw.keyLeftShift = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.gameplay.holdPressed);

    raw = RawInput{};
    raw.keyP = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.gameplay.pausePressed);
    raw = RawInput{};
    poll(mapper, raw);
    raw.keyEscape = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.gameplay.pausePressed);
    BF_TEST(mapped.ui.back);
}

void test_ui_key_mapping_and_alt_enter() {
    InputMapper mapper;
    RawInput raw{};
    raw.keyEnter = true;
    MappedInput mapped = poll(mapper, raw);
    BF_TEST(mapped.ui.confirm);
    BF_TEST(!mapped.ui.fullscreen);
    mapped = poll(mapper, raw);
    BF_TEST(!mapped.ui.confirm);
    poll(mapper, RawInput{});

    // Alt+Enter toggles fullscreen and must not also activate a menu item.
    raw = RawInput{};
    raw.keyLeftAlt = true;
    raw.keyEnter = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.ui.fullscreen);
    BF_TEST(!mapped.ui.confirm);
    mapped = poll(mapper, raw);
    BF_TEST(!mapped.ui.fullscreen);
    raw.keyEnter = false;
    poll(mapper, raw);
    raw.keyEnter = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.ui.fullscreen);

    poll(mapper, RawInput{});
    raw = RawInput{};
    raw.keyF11 = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.ui.fullscreen);
    mapped = poll(mapper, raw);
    BF_TEST(!mapped.ui.fullscreen);

    raw = RawInput{};
    raw.keySpace = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.ui.confirm);
    BF_TEST(mapped.gameplay.hardDropPressed);

    raw = RawInput{};
    raw.keyEscape = true;
    raw.keyQ = true;
    raw.keyM = true;
    raw.keyN = true;
    raw.keyR = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.ui.back);
    BF_TEST(mapped.ui.quit);
    BF_TEST(mapped.ui.toggleSound);
    BF_TEST(mapped.ui.toggleMusic);
    BF_TEST(mapped.ui.restart);
    mapped = poll(mapper, raw);
    BF_TEST(!mapped.ui.back);
    BF_TEST(!mapped.ui.quit);
    BF_TEST(!mapped.ui.toggleSound);
    BF_TEST(!mapped.ui.toggleMusic);
    BF_TEST(!mapped.ui.restart);

    raw = RawInput{};
    raw.mouseClicked = true;
    raw.mouseX = 321;
    raw.mouseY = 456;
    raw.windowFocused = false;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.ui.mouseClicked);
    BF_TEST_EQ(mapped.ui.mouseX, 321);
    BF_TEST_EQ(mapped.ui.mouseY, 456);
    BF_TEST(!mapped.ui.windowFocused);
}

void test_menu_key_repeat_timing() {
    InputMapper mapper;
    RawInput raw{};
    raw.arrowDown = true;

    MappedInput mapped = poll(mapper, raw, 1.0 / 60.0);
    BF_TEST(mapped.ui.down);
    BF_TEST(!mapped.ui.downRepeat);

    mapped = poll(mapper, raw, 0.2);
    BF_TEST(!mapped.ui.down);
    BF_TEST(!mapped.ui.downRepeat);

    mapped = poll(mapper, raw, 0.1);
    BF_TEST(!mapped.ui.down);
    BF_TEST(!mapped.ui.downRepeat);

    mapped = poll(mapper, raw, 0.06);  // past 0.35s delay
    BF_TEST(!mapped.ui.down);
    BF_TEST(mapped.ui.downRepeat);

    mapped = poll(mapper, raw, 0.05);  // inside the 0.09s interval
    BF_TEST(!mapped.ui.downRepeat);
    mapped = poll(mapper, raw, 0.05);
    BF_TEST(mapped.ui.downRepeat);

    // Release resets both the fresh-press edge and the repeat timer.
    raw.arrowDown = false;
    mapped = poll(mapper, raw);
    BF_TEST(!mapped.ui.down);
    BF_TEST(!mapped.ui.downRepeat);
    raw.arrowDown = true;
    mapped = poll(mapper, raw);
    BF_TEST(mapped.ui.down);
    BF_TEST(!mapped.ui.downRepeat);

    // W repeats the same way; left/right never generate repeat events.
    InputMapper upMapper;
    raw = RawInput{};
    raw.keyW = true;
    raw.keyA = true;
    mapped = poll(upMapper, raw);
    BF_TEST(mapped.ui.up);
    BF_TEST(mapped.ui.left);
    mapped = poll(upMapper, raw, 0.5);
    BF_TEST(mapped.ui.upRepeat);
    BF_TEST(!mapped.ui.left);
}

void test_rebase_suppresses_held_navigation() {
    InputMapper mapper;
    RawInput raw{};
    raw.arrowDown = true;
    MappedInput mapped = poll(mapper, raw, 0.5);
    BF_TEST(mapped.ui.down);
    mapped = poll(mapper, raw, 0.5);
    BF_TEST(mapped.ui.downRepeat);

    // Entering a new screen while Down is still held must not immediately move
    // or repeat; the repeat clock restarts only after release or the delay.
    mapper.rebaseUiNavigation(raw);
    mapped = poll(mapper, raw, 0.01);
    BF_TEST(!mapped.ui.down);
    BF_TEST(!mapped.ui.downRepeat);
    mapped = poll(mapper, raw, 0.2);
    BF_TEST(!mapped.ui.downRepeat);
    mapped = poll(mapper, raw, 0.2);
    BF_TEST(mapped.ui.downRepeat);

    raw.arrowDown = false;
    mapped = poll(mapper, raw, 0.01);
    BF_TEST(!mapped.ui.downRepeat);
    raw.arrowDown = true;
    mapped = poll(mapper, raw, 0.01);
    BF_TEST(mapped.ui.down);
}

}  // namespace

int run_input_tests() {
    counts().reset();

    test_gameplay_key_mapping_and_edges();
    test_ui_key_mapping_and_alt_enter();
    test_menu_key_repeat_timing();
    test_rebase_suppresses_held_navigation();

    std::cout << "input_tests: " << (counts().run - counts().failed) << "/" << counts().run
              << " assertions passed\n";
    return counts().failed;
}
