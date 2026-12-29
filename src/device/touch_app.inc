// Included inside app.cpp's device-local namespace, after buildLocalFrame().
// Connects the touch layout to the same navigation functions the buttons use.
touch::Tracker touchTracker;
touch::Layout touchLayout;
uint8_t touchKeyPage = touch::LOWER;
uint8_t touchHoldPercent = 0;
// Facts about the list that is on screen, for turning a tapped row into a move.
int shownSelected = -1;
size_t shownFirst = 0, shownRows = 0, shownTotal = 0;
bool shownList = false;

String withoutM5(String text) {
    // Shared transport messages name the M5 boards.
    text.replace("Restart M5", "Restart this device");
    text.replace("restart M5", "restart this device");
    return text;
}

void addTouchControls(ui::Frame& frame) {
    const bool busy = transportStatus().busy || jobBusy.load();
    const bool home = actionMenu && homeMenu && frame.screen == ui::Screen::Menu && !networkPrompt;
    frame.footer.clear();
    frame.canBack = !busy && !home;
    frame.canCancel = !busy || transportCanCancel() || jobBusy.load();
    frame.battery = board::batteryPercent();
    frame.pressedHit = int(touchTracker.pressed());
    frame.pressedValue = touchTracker.pressedValue();
    if (noticeUntil && int32_t(noticeUntil - millis()) > 0) frame.notice = standard(notice);
    switch (frame.screen) {
    case ui::Screen::Detail: frame.action = "Options"; break;
    case ui::Screen::Info: frame.action = "Done"; frame.body = standard(withoutM5(frame.body.c_str())); break;
    case ui::Screen::Setup: frame.action = "Initialize storage"; break;
    case ui::Screen::Loaded: if (localPage != LocalPage::History) frame.action = "History"; break;
    case ui::Screen::Progress:
        if (transportStatus().busy) frame.eyebrow = "Keep USB connected";
        frame.body = standard(withoutM5(frame.body.c_str()));
        break;
    case ui::Screen::Confirm: frame.eyebrow = "Confirmation required"; frame.holdPercent = touchHoldPercent; break;
    case ui::Screen::Editor:
        if (textEditor.target() != local::EditTarget::Password) frame.eyebrow.clear();
        frame.keyPage = touchKeyPage;
        break;
    default: break;
    }
    if (frame.screen != ui::Screen::Editor) touchKeyPage = touch::LOWER;
    shownList = !frame.rows.empty();
    shownFirst = frame.firstRow; shownRows = frame.rows.size(); shownTotal = frame.rowTotal;
    shownSelected = -1;
    for (size_t i = 0; i < frame.rows.size(); ++i) if (frame.rows[i].selected) shownSelected = int(i);
}

void paintTouch(const ui::Frame& frame) { touchLayout = touch::render(frame, screenCanvas); }

touch::Event pollTouch(bool buttonDown) {
    const uint32_t now = millis();
    const auto sample = board::readTouch();
    if (sample.down || buttonDown) board::noteActivity(now);
    board::idleTick(now, jobBusy.load() || transportStatus().busy);
    const auto before = touchTracker.pressed();
    const int valueBefore = touchTracker.pressedValue();
    const auto event = touchTracker.update(sample.down, sample.x, sample.y, touchLayout);
    if (touchTracker.pressed() != before || touchTracker.pressedValue() != valueBefore) dirty = true;
    return event;
}

void scrollTouch(int direction) {
    if (confirmInstall || localConfirmation != LocalConfirmation::None || searchPicker || wifiConnecting || networkWaiting) return;
    if (shownList) {
        // Buttons wrap around the ends of a list; a finger stops there.
        if (shownSelected < 0) return;
        const size_t current = shownFirst + size_t(shownSelected);
        if (direction > 0 ? current + 1 < shownTotal : current > 0) moveLocal(direction);
    } else if (localPage == LocalPage::Info || (detail && localPage == LocalPage::Home)) {
        const size_t offset = localPage == LocalPage::Info ? localInfoOffset : detailOffset;
        if (direction > 0 ? touchLayout.textTruncated : offset > 0) moveLocal(direction);
    }
}

void handleTouch(const touch::Event& event) {
    using touch::Hit;
    if (event.gesture == touch::Gesture::ScrollDown) { scrollTouch(1); return; }
    if (event.gesture == touch::Gesture::ScrollUp) { scrollTouch(-1); return; }
    if (event.gesture != touch::Gesture::Tap) return;
    dirty = true;
    switch (event.target.hit) {
    case Hit::Back: case Hit::Cancel: backLocal(); break;
    case Hit::Home: showHome(); break;
    case Hit::Primary: activateLocal(); break;
    case Hit::Row:
        if (event.target.value != shownSelected && shownSelected >= 0) moveLocal(event.target.value - shownSelected);
        if (localPage != LocalPage::History || actionMenu) activateLocal();
        break;
    case Hit::Key:
        if (!searchPicker) break;
        textEditor.type(char(event.target.value));
        if (touchKeyPage == touch::UPPER) touchKeyPage = touch::LOWER;
        break;
    case Hit::Backspace: if (searchPicker) textEditor.backspace(); break;
    case Hit::Shift:
        touchKeyPage = touchKeyPage == touch::LOWER ? touch::UPPER : touchKeyPage == touch::UPPER ? touch::LOWER
                     : touchKeyPage == touch::NUMBERS ? touch::SYMBOLS : touch::NUMBERS;
        break;
    case Hit::Symbols: touchKeyPage = touchKeyPage <= touch::UPPER ? touch::NUMBERS : touch::LOWER; break;
    case Hit::Reveal: if (searchPicker) textEditor.togglePasswordVisibility(); break;
    case Hit::Done: if (searchPicker) completeEditor(); break;
    default: break;
    }
}

void showHoldProgress(uint32_t heldMs) {
    const uint8_t percent = heldMs >= 2000 ? 100 : uint8_t(heldMs / 100 * 5);
    if (percent != touchHoldPercent) { touchHoldPercent = percent; dirty = true; }
}
