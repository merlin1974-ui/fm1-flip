#pragma once
#include "device/presentation.h"

namespace device::presentation {

// Off-screen canvas with proportional fonts for the larger touch panels.
// Text size 1 is body text and 2 is headings.
template<class Buffer, class Font>
class TouchCanvas final : public Canvas {
public:
    TouchCanvas(Buffer& buffer, const Font* body, const Font* heading) : buffer_(buffer), body_(body), heading_(heading) {}
    int width() const override { return buffer_.width(); }
    int height() const override { return buffer_.height(); }
    void beginFrame(Color color) override { buffer_.fillScreen(rgb(color)); }
    void rect(int x, int y, int w, int h, Color color, int radius = 0) override {
        if (radius) buffer_.fillSmoothRoundRect(x, y, w, h, radius, rgb(color));
        else buffer_.fillRect(x, y, w, h, rgb(color));
    }
    void text(int x, int y, const std::string& value, Color color, int scale = 1) override {
        buffer_.setFont(scale > 1 ? heading_ : body_);
        buffer_.setTextColor(rgb(color));
        buffer_.drawString(value.c_str(), x, y);
    }
    int textWidth(const std::string& value, int scale = 1) const override {
        buffer_.setFont(scale > 1 ? heading_ : body_);
        return buffer_.textWidth(value.c_str());
    }
    void present() override { buffer_.pushSprite(0, 0); }
private:
    Buffer& buffer_;
    const Font *body_, *heading_;
};

} // namespace device::presentation
