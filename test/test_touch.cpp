#include "device/touch_ui.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace device;
using namespace device::presentation;
using touch::Gesture;
using touch::Hit;

struct TestCanvas : Canvas {
    std::vector<std::string> texts;
    int presents = 0, frames = 0;
    int width() const override { return 410; }
    int height() const override { return 502; }
    void beginFrame(Color) override { ++frames; texts.clear(); }
    void rect(int x, int y, int w, int h, Color, int = 0) override { assert(x >= 0 && y >= 0 && w >= 0 && h >= 0 && x + w <= 410 && y + h <= 502); }
    void text(int x, int y, const std::string& value, Color, int scale = 1) override {
        assert(x >= 0 && y >= 0 && x + textWidth(value, scale) <= 410 && y + 12 * scale <= 502);
        texts.push_back(value);
    }
    int textWidth(const std::string& value, int scale = 1) const override { return int(value.size()) * (scale > 1 ? 14 : 11); }
    void present() override { ++presents; }
};

const touch::Target* find(const touch::Layout& layout, Hit hit, int value = 0) {
    for (const auto& target : layout.targets) if (target.hit == hit && target.value == value) return &target;
    return nullptr;
}
touch::Event tap(touch::Tracker& tracker, const touch::Layout& layout, const touch::Target& target) {
    const int x = target.rect.x + target.rect.w / 2, y = target.rect.y + target.rect.h / 2;
    assert(tracker.update(true, x, y, layout).gesture == Gesture::None);
    return tracker.update(false, x, y, layout);
}
void noOverlap(const touch::Layout& layout) {
    for (size_t i = 0; i < layout.targets.size(); ++i)
        for (size_t j = i + 1; j < layout.targets.size(); ++j) {
            const auto &a = layout.targets[i].rect, &b = layout.targets[j].rect;
            const bool apart = a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y;
            assert(apart);
        }
}

int main() {
    TestCanvas canvas;
    touch::Tracker tracker;

    Frame list;
    list.title = "Discover"; list.canBack = true; list.firstRow = 4; list.rowTotal = 30;
    for (int i = 0; i < 4; ++i) list.rows.push_back({"Firmware " + std::to_string(i), "Maker / 1.0", "SAVED", i == 1});
    auto layout = touch::render(list, canvas);
    assert(canvas.frames == 1 && canvas.presents == 1);
    noOverlap(layout);
    for (int row = 0; row < 4; ++row) {
        const auto event = tap(tracker, layout, *find(layout, Hit::Row, row));
        assert(event.gesture == Gesture::Tap && event.target.hit == Hit::Row && event.target.value == row);
    }
    assert(tap(tracker, layout, *find(layout, Hit::Back)).target.hit == Hit::Back);
    assert(tap(tracker, layout, *find(layout, Hit::Home)).target.hit == Hit::Home);

    // A drag scrolls once per step and never also taps.
    assert(tracker.update(true, 200, 300, layout).gesture == Gesture::None);
    int down = 0;
    for (int y = 300; y >= 150; y -= 10) down += tracker.update(true, 200, y, layout).gesture == Gesture::ScrollDown;
    assert(down == 3);
    assert(tracker.update(false, 200, 150, layout).gesture == Gesture::None);

    // The list changing under a finger drops the tap instead of hitting a new row.
    auto changed = list; changed.rows[2].title = "Another firmware";
    const auto after = touch::render(changed, canvas);
    tracker.update(true, 200, 280, layout);
    tracker.update(true, 200, 280, after);
    assert(tracker.update(false, 200, 280, after).gesture == Gesture::None);

    // Confirmation needs a press that starts on the button and stays there.
    Frame confirm;
    confirm.screen = Screen::Confirm; confirm.title = "Review"; confirm.heading = "Install firmware?";
    confirm.canBack = true; confirm.canCancel = true;
    auto review = touch::render(confirm, canvas);
    noOverlap(review);
    const auto hold = find(review, Hit::Confirm)->rect;
    tracker.update(true, 200, hold.y + 40, review);
    assert(tracker.holdingConfirm());
    confirm.holdPercent = 50; confirm.pressedHit = int(Hit::Confirm);
    review = touch::render(confirm, canvas); // progress repaint keeps the hold
    tracker.update(true, 210, hold.y + 60, review);
    assert(tracker.holdingConfirm());
    tracker.update(true, 210, hold.y - 40, review);
    assert(!tracker.holdingConfirm());
    tracker.update(true, 210, hold.y + 40, review);
    assert(!tracker.holdingConfirm()); // sliding back does not resume
    assert(tracker.update(false, 210, hold.y + 40, review).gesture == Gesture::None);
    tracker.update(true, 200, 120, review); // starting elsewhere never arms it
    tracker.update(true, 200, hold.y + 40, review);
    assert(!tracker.holdingConfirm());
    tracker.update(false, 0, 0, review);
    // A finger resting where the button appears must lift first.
    tracker.update(true, 200, hold.y + 40, layout);
    tracker.update(true, 200, hold.y + 40, review);
    assert(!tracker.holdingConfirm());
    tracker.update(false, 0, 0, review);
    assert(tap(tracker, review, *find(review, Hit::Cancel)).target.hit == Hit::Cancel);

    // Every printable ASCII character can be typed.
    std::set<char> typed;
    for (unsigned page = 0; page < 4; ++page) {
        Frame editor;
        editor.screen = Screen::Editor; editor.title = "Wi-Fi key"; editor.canBack = true; editor.keyPage = page;
        editor.editorValue = std::string(63, '*');
        const auto keys = touch::render(editor, canvas);
        noOverlap(keys);
        for (auto hit : {Hit::Done, Hit::Backspace, Hit::Shift, Hit::Symbols, Hit::Reveal}) assert(find(keys, hit));
        for (const auto& target : keys.targets) if (target.hit == Hit::Key) {
            const auto event = tap(tracker, keys, target);
            assert(event.gesture == Gesture::Tap && event.target.value == target.value);
            typed.insert(char(target.value));
        }
        // Sliding from one key to its neighbour types the neighbour.
        const auto& first = *find(keys, Hit::Key, page == 0 ? 'q' : page == 1 ? 'Q' : page == 2 ? '1' : '[');
        tracker.update(true, first.rect.x + 5, first.rect.y + 20, keys);
        tracker.update(true, first.rect.x + first.rect.w + 5, first.rect.y + 20, keys);
        assert(tracker.update(false, 0, 0, keys).target.value == (page == 0 ? 'w' : page == 1 ? 'W' : page == 2 ? '2' : ']'));
    }
    for (char c = 32; c < 127; ++c) assert(typed.count(c));

    // While flash is being written there is nothing to press at all.
    Frame busy;
    busy.screen = Screen::Progress; busy.busy = true; busy.heading = "Writing"; busy.completed = 1; busy.total = 2;
    assert(touch::render(busy, canvas).targets.empty());
    busy.canCancel = true;
    assert(find(touch::render(busy, canvas), Hit::Cancel));

    Frame info;
    info.screen = Screen::Info; info.action = "Done"; info.canBack = true; info.title = "Last result";
    info.body = std::string(200, 'x');
    for (int i = 0; i < 80; ++i) info.body += " words";
    assert(touch::render(info, canvas).textTruncated);
    info.body = "Short";
    layout = touch::render(info, canvas);
    assert(!layout.textTruncated);
    noOverlap(layout);
    std::cout << "touch layout, gestures and keyboard passed\n";
}
