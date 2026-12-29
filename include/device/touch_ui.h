#pragma once
#include "device/presentation.h"
#include <vector>

// Layout and gesture handling for touch boards. No Arduino or display types
// here: the renderer, hit testing and gestures all run in native tests.
namespace device::touch {

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    bool contains(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

enum class Hit : uint8_t {
    None, Back, Home, Row, Primary, Confirm, Cancel,
    Key, Backspace, Shift, Symbols, Done, Reveal
};
struct Target { Rect rect; Hit hit = Hit::None; int value = 0; };

enum KeyPage : uint8_t { LOWER, UPPER, NUMBERS, SYMBOLS };

// What one painted frame offers to a finger. id changes whenever the same
// position could mean something else, so a stale press is never delivered.
struct Layout {
    std::vector<Target> targets;
    uint32_t id = 0;
    bool textTruncated = false;
    const Target* at(int x, int y) const;
};

Layout render(const presentation::Frame& frame, presentation::Canvas& canvas);

enum class Gesture : uint8_t { None, Tap, ScrollDown, ScrollUp };
struct Event { Gesture gesture = Gesture::None; Target target; };

class Tracker {
public:
    static constexpr int SLOP = 18, SCROLL_STEP = 48;
    Event update(bool down, int x, int y, const Layout& layout);
    // The target under a finger that has not turned into a scroll.
    Hit pressed() const { return down_ && !dragging_ ? target_.hit : Hit::None; }
    int pressedValue() const { return target_.value; }
    // True only while the finger that landed on Confirm is still inside it.
    bool holdingConfirm() const { return pressed() == Hit::Confirm && inside_; }
    void cancel() { dragging_ = true; target_ = {}; }
private:
    static bool isKey(Hit hit) { return hit >= Hit::Key && hit <= Hit::Done; }
    bool down_ = false, dragging_ = false, inside_ = false;
    int startX_ = 0, startY_ = 0, anchorY_ = 0;
    uint32_t layoutId_ = 0;
    Target target_;
};

} // namespace device::touch
