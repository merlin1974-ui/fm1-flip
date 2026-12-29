#include "device/touch_ui.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace device::touch {
using namespace presentation;
namespace {
constexpr int SMALL = 1, LARGE = 2;           // Canvas text sizes
constexpr int SMALL_LINE = 24, LARGE_LINE = 32;
constexpr int MARGIN = 18;                     // the panel has rounded corners

constexpr const char* KEYS[][3] = {
    {"qwertyuiop", "asdfghjkl", "zxcvbnm"},
    {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"},
    {"1234567890", "-/:;()$&@\"", ".,?!'"},
    {"[]{}#%^*+=", "_\\|~<>`", ".,?!'"},
};

// Wraps on spaces; returns the y below the last line and reports truncation.
int paragraph(Canvas& canvas, const std::string& value, int x, int y, int width, int lines,
              Color color, bool& truncated) {
    size_t begin = 0;
    int line = 0;
    while (begin < value.size() && line < lines) {
        size_t end = begin, lastSpace = std::string::npos;
        while (end < value.size() && value[end] != '\n') {
            if (value[end] == ' ') lastSpace = end;
            if (canvas.textWidth(value.substr(begin, end - begin + 1), SMALL) > width) break;
            ++end;
        }
        if (end < value.size() && value[end] != '\n' && lastSpace != std::string::npos && lastSpace > begin) end = lastSpace;
        if (end == begin) ++end;
        std::string text = value.substr(begin, end - begin);
        begin = end;
        while (begin < value.size() && (value[begin] == ' ' || value[begin] == '\n')) ++begin;
        ++line;
        if (line == lines && begin < value.size()) { truncated = true; text = fit(text + "...", canvas, width, SMALL); }
        canvas.text(x, y, text, color, SMALL);
        y += SMALL_LINE;
    }
    return y;
}

void centered(Canvas& canvas, const Rect& r, const std::string& value, Color color, int size) {
    const std::string text = fit(value, canvas, r.w - 12, size);
    canvas.text(r.x + (r.w - canvas.textWidth(text, size)) / 2, r.y + (r.h - (size == LARGE ? 24 : 18)) / 2, text, color, size);
}

void button(Canvas& canvas, Layout& layout, const Rect& r, const std::string& label, Hit hit, bool pressed,
            Color fill = Color::Surface, Color ink = Color::Text) {
    canvas.rect(r.x, r.y, r.w, r.h, pressed ? Color::Accent : fill, 16);
    centered(canvas, r, label, pressed ? Color::AccentText : ink, r.h >= 50 ? LARGE : SMALL);
    layout.targets.push_back({r, hit, 0});
}

void keyboard(const Frame& frame, Canvas& canvas, Layout& layout) {
    const int width = canvas.width(), top = 160, pitch = 70, keyHeight = 64;
    const unsigned page = std::min<unsigned>(frame.keyPage, SYMBOLS);
    auto key = [&](Rect r, const std::string& label, Hit hit, int value, bool special) {
        const bool pressed = frame.pressedHit == int(hit) && frame.pressedValue == value;
        canvas.rect(r.x + 2, r.y, r.w - 4, r.h, pressed ? Color::Accent : special ? Color::Selected : Color::Surface, 8);
        centered(canvas, {r.x - 6, r.y, r.w + 12, r.h}, label, pressed ? Color::AccentText : Color::Text, label.size() > 2 ? SMALL : LARGE);
        // Hit areas have no gaps between them, also vertically.
        layout.targets.push_back({{r.x, r.y - (pitch - keyHeight) / 2, r.w, pitch}, hit, value});
    };
    for (int row = 0; row < 3; ++row) {
        const char* chars = KEYS[page][row];
        const int count = int(strlen(chars)), y = top + row * pitch;
        const int side = row == 2 ? 60 : 0;
        const int keyWidth = std::min(page >= NUMBERS && row == 2 ? 56 : 40, (width - 8 - 2 * side) / count);
        int x = (width - keyWidth * count) / 2;
        if (row == 2) {
            if (page < NUMBERS) key({4, y, side - 4, keyHeight}, page == UPPER ? "ABC" : "abc", Hit::Shift, 0, true);
            else key({4, y, side - 4, keyHeight}, page == NUMBERS ? "#+=" : "123", Hit::Shift, 0, true);
            key({width - side, y, side - 4, keyHeight}, "DEL", Hit::Backspace, 0, true);
        }
        for (int i = 0; i < count; ++i, x += keyWidth) key({x, y, keyWidth, keyHeight}, std::string(1, chars[i]), Hit::Key, chars[i], false);
    }
    const int y = top + 3 * pitch;
    key({14, y, 84, keyHeight}, page < NUMBERS ? "123" : "abc", Hit::Symbols, 0, true);
    key({100, y, 196, keyHeight}, "space", Hit::Key, ' ', false);
    key({298, y, 98, keyHeight}, "OK", Hit::Done, 0, true);
}

uint32_t identity(const Frame& frame) {
    uint32_t hash = 2166136261u;
    auto add = [&](const std::string& value) {
        for (unsigned char c : value) { hash ^= c; hash *= 16777619u; }
        hash ^= 255; hash *= 16777619u;
    };
    add(std::to_string(int(frame.screen)));
    add(frame.title); add(frame.action); add(frame.heading); add(frame.subtitle);
    add(std::to_string(frame.firstRow));
    for (const auto& row : frame.rows) { add(row.title); add(row.subtitle); }
    add(std::to_string(frame.canBack * 2 + frame.canCancel));
    return hash;
}
} // namespace

const Target* Layout::at(int x, int y) const {
    for (const auto& target : targets) if (target.rect.contains(x, y)) return &target;
    return nullptr;
}

Layout render(const Frame& frame, Canvas& canvas) {
    Layout layout;
    layout.id = identity(frame);
    const int width = canvas.width();
    auto pressed = [&](Hit hit, int value = 0) { return frame.pressedHit == int(hit) && frame.pressedValue == value; };
    canvas.beginFrame(Color::Black);

    // Header: back, title and status. Kept clear of the rounded corners.
    int titleX = 34;
    if (frame.canBack) {
        canvas.rect(26, 26, 50, 50, pressed(Hit::Back) ? Color::Accent : Color::Surface, 25);
        centered(canvas, {26, 25, 50, 50}, "<", pressed(Hit::Back) ? Color::AccentText : Color::Text, LARGE);
        layout.targets.push_back({{0, 0, 92, 86}, Hit::Back, 0});
        titleX = 90;
    }
    int right = width - 36;
    if (frame.battery >= 0) {
        const std::string text = std::to_string(frame.battery) + "%";
        right -= canvas.textWidth(text, SMALL);
        canvas.text(right, 30, text, frame.battery < 20 ? Color::Danger : Color::Muted, SMALL);
        right -= 12;
    }
    if (frame.wifiConnected) {
        right -= 20;
        for (int i = 0; i < 3; ++i) canvas.rect(right + i * 7, 46 - (i + 1) * 5, 4, (i + 1) * 5, Color::Success);
        right -= 10;
    }
    canvas.text(titleX, 26, fit(frame.title, canvas, right - titleX, LARGE), frame.warning ? Color::Warning : Color::Text, LARGE);
    int statusWidth = 0;
    if (!frame.right.empty()) {
        const std::string text = fit(frame.right, canvas, 120, SMALL);
        statusWidth = canvas.textWidth(text, SMALL) + 10;
        canvas.text(width - MARGIN - statusWidth + 10, 58, text, frame.connected ? Color::Accent : Color::Muted, SMALL);
    }
    canvas.text(titleX, 58, fit(frame.eyebrow, canvas, width - MARGIN - statusWidth - titleX, SMALL), Color::Muted, SMALL);

    const int inner = width - 2 * MARGIN;
    const Rect bottom{125, 442, 160, 46};
    const Rect primary{MARGIN, 350, inner, 58};

    if (frame.screen == Screen::Editor) {
        const bool masked = !frame.editorValue.empty() && frame.editorValue.find_first_not_of('*') == std::string::npos;
        canvas.rect(MARGIN, 90, inner, 54, Color::Surface, 12);
        std::string value = frame.editorValue;
        while (!value.empty() && canvas.textWidth(value + "_", LARGE) > inner - 28) value.erase(0, 1);
        canvas.text(MARGIN + 14, 104, value + "_", Color::Text, LARGE);
        layout.targets.push_back({{MARGIN, 88, inner, 58}, Hit::Reveal, 0});
        keyboard(frame, canvas, layout);
        if (masked) centered(canvas, {60, 446, width - 120, 30}, "Tap the text to show it", Color::Muted, SMALL);
        canvas.present();
        return layout;
    }

    if (!frame.rows.empty()) {
        int y = 90;
        for (size_t i = 0; i < frame.rows.size(); ++i, y += 80) {
            if (y + 74 > 412) break;
            const auto& row = frame.rows[i];
            const bool down = pressed(Hit::Row, int(i));
            canvas.rect(10, y, width - 20, 74, down ? Color::Accent : row.selected ? Color::Selected : Color::Surface, 14);
            const Color ink = down ? Color::AccentText : Color::Text;
            const int badge = row.badge.empty() ? 0 : canvas.textWidth(row.badge, SMALL) + 12;
            canvas.text(26, y + 12, fit(row.title, canvas, width - 52 - badge, LARGE), ink, LARGE);
            canvas.text(26, y + 45, fit(row.subtitle, canvas, width - 52, SMALL), down ? ink : Color::Muted, SMALL);
            if (badge) canvas.text(width - 26 - badge + 12, y + 14, row.badge, down ? ink : Color::Accent, SMALL);
            layout.targets.push_back({{0, y - 3, width, 80}, Hit::Row, int(i)});
        }
        // Position in a longer list.
        if (frame.rowTotal > frame.rows.size()) {
            const int track = 316, bar = std::max<int>(24, track * int(frame.rows.size()) / int(frame.rowTotal));
            canvas.rect(width - 5, 90, 3, track, Color::Surface, 1);
            canvas.rect(width - 5, 90 + (track - bar) * int(frame.firstRow) / int(frame.rowTotal - frame.rows.size()), 3, bar, Color::Accent, 1);
        }
    } else {
        int y = 98;
        const bool confirm = frame.screen == Screen::Confirm, progress = frame.screen == Screen::Progress;
        const bool hasPrimary = !frame.action.empty();
        const int limit = confirm ? 308 : progress ? 306 : hasPrimary ? 344 : 408;
        if (!frame.badge.empty() && !confirm) {
            const std::string text = fit(frame.badge, canvas, inner - 24, SMALL);
            canvas.rect(MARGIN, y, canvas.textWidth(text, SMALL) + 24, 32, Color::Surface, 12);
            canvas.text(MARGIN + 12, y + 7, text, frame.warning ? Color::Warning : Color::Accent, SMALL);
            y += 42;
        }
        if (!frame.heading.empty()) { canvas.text(MARGIN, y, fit(frame.heading, canvas, inner, LARGE), Color::Text, LARGE); y += LARGE_LINE + 4; }
        if (!frame.subtitle.empty()) { canvas.text(MARGIN, y, fit(frame.subtitle, canvas, inner, SMALL), confirm ? Color::Accent : Color::Muted, SMALL); y += SMALL_LINE + 6; }
        paragraph(canvas, frame.body, MARGIN, y, inner, std::max(1, (limit - y) / SMALL_LINE), Color::Muted, layout.textTruncated);
        if (progress) {
            canvas.rect(MARGIN, 318, inner, 14, Color::Line, 7);
            const int filled = frame.total ? int(std::min<uint64_t>(inner, uint64_t(frame.completed) * inner / frame.total)) : 0;
            if (filled >= 14) canvas.rect(MARGIN, 318, filled, 14, Color::Accent, 7);
            canvas.text(MARGIN, 344, frame.total ? std::to_string(uint64_t(frame.completed) * 100 / frame.total) + "%" : "Working...", Color::Text, LARGE);
        }
        if (confirm) {
            const Rect hold{MARGIN, 316, inner, 90};
            canvas.rect(hold.x, hold.y, hold.w, hold.h, Color::Selected, 20);
            canvas.rect(hold.x + 20, hold.y + 66, hold.w - 40, 10, Color::Line, 5);
            const int filled = (hold.w - 40) * int(std::min<unsigned>(frame.holdPercent, 100)) / 100;
            if (filled >= 10) canvas.rect(hold.x + 20, hold.y + 66, filled, 10, Color::Warning, 5);
            centered(canvas, {hold.x, hold.y, hold.w, 66}, "Hold for 2 seconds", Color::Text, LARGE);
            layout.targets.push_back({hold, Hit::Confirm, 0});
        } else if (hasPrimary) {
            button(canvas, layout, primary, frame.action, Hit::Primary, pressed(Hit::Primary), Color::Selected, Color::Accent);
        }
    }

    if (frame.screen == Screen::Confirm || (frame.screen == Screen::Progress && frame.canCancel))
        button(canvas, layout, bottom, "Cancel", Hit::Cancel, pressed(Hit::Cancel));
    else if (frame.screen == Screen::Progress)
        centered(canvas, {40, 446, width - 80, 30}, "Do not disconnect", Color::Warning, SMALL);
    else if (frame.canBack)
        button(canvas, layout, bottom, "Home", Hit::Home, pressed(Hit::Home));
    if (!frame.notice.empty()) {
        // A notice covers the strip above the bottom button, never a button.
        canvas.rect(0, 412, width, 28, Color::Black);
        centered(canvas, {10, 412, width - 20, 26}, frame.notice, Color::Warning, SMALL);
    }
    canvas.present();
    return layout;
}

Event Tracker::update(bool down, int x, int y, const Layout& layout) {
    if (down && !down_) {
        down_ = true; dragging_ = false;
        startX_ = x; startY_ = anchorY_ = y;
        layoutId_ = layout.id;
        const Target* target = layout.at(x, y);
        target_ = target ? *target : Target{};
        inside_ = target;
        return {};
    }
    if (!down) {
        if (!down_) return {};
        down_ = false;
        const bool tap = !dragging_ && inside_ && target_.hit != Hit::None && target_.hit != Hit::Confirm && layoutId_ == layout.id;
        const Event event = tap ? Event{Gesture::Tap, target_} : Event{};
        target_ = {}; inside_ = false;
        return event;
    }
    if (!dragging_ && layoutId_ != layout.id) { cancel(); return {}; }
    if (!dragging_ && isKey(target_.hit)) {
        // Slide to correct a key before lifting.
        const Target* target = layout.at(x, y);
        inside_ = target && isKey(target->hit);
        if (inside_) target_ = *target;
        return {};
    }
    if (!dragging_ && target_.hit == Hit::Confirm) {
        inside_ = target_.rect.contains(x, y);
        if (!inside_) cancel(); // sliding off always means starting again
        return {};
    }
    if (!dragging_ && (std::abs(x - startX_) > SLOP || std::abs(y - startY_) > SLOP)) { cancel(); anchorY_ = startY_; }
    if (dragging_) {
        if (anchorY_ - y >= SCROLL_STEP) { anchorY_ -= SCROLL_STEP; return {Gesture::ScrollDown, {}}; }
        if (y - anchorY_ >= SCROLL_STEP) { anchorY_ += SCROLL_STEP; return {Gesture::ScrollUp, {}}; }
    }
    return {};
}

} // namespace device::touch
