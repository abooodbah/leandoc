// Where a document window opens on macOS (issue #76): the frame saved when a
// window was last moved, resized or closed, kept only if it is still on a
// display. Header only and free of platform calls, so
// tests/hosts/HostLogicTests.cpp checks it on every system.
#pragma once

#include <algorithm>
#include <optional>
#include <vector>

namespace leandoc::window_frame {

// A rectangle in screen points. On macOS the origin is the bottom left
// corner of the main display; nothing here depends on which way y grows.
struct Rect {
    double x = 0;
    double y = 0;
    double width = 0;
    double height = 0;
};

inline bool operator==(const Rect& left, const Rect& right) {
    return left.x == right.x && left.y == right.y && left.width == right.width &&
           left.height == right.height;
}

// Zero when the rectangles only touch or do not meet.
inline double IntersectionArea(const Rect& first, const Rect& second) {
    const double width =
        std::min(first.x + first.width, second.x + second.width) - std::max(first.x, second.x);
    const double height =
        std::min(first.y + first.height, second.y + second.height) - std::max(first.y, second.y);
    return width > 0 && height > 0 ? width * height : 0;
}

// The frame no larger than the area, moved the least distance to lie inside it.
inline Rect FitInside(Rect frame, const Rect& area) {
    frame.width = std::min(frame.width, area.width);
    frame.height = std::min(frame.height, area.height);
    frame.x = std::clamp(frame.x, area.x, area.x + area.width - frame.width);
    frame.y = std::clamp(frame.y, area.y, area.y + area.height - frame.height);
    return frame;
}

// The frame no larger than the area, centred in it.
inline Rect CenterIn(Rect frame, const Rect& area) {
    frame.width = std::min(frame.width, area.width);
    frame.height = std::min(frame.height, area.height);
    frame.x = area.x + (area.width - frame.width) / 2;
    frame.y = area.y + (area.height - frame.height) / 2;
    return frame;
}

// screens: the visible frame of every display, the main display first.
// saved: the frame to restore, if there is one.
// fallback: the window's default frame; only its size is used when there
// are displays.
//
// A saved frame goes to the display it overlaps most, made no larger than
// that display and moved fully onto it. A saved frame that overlaps no
// display, for example one left on a display that was unplugged, or one
// with no area, is dropped, and the default frame is centred on the main
// display.
inline Rect ChooseFrame(const std::optional<Rect>& saved, const std::vector<Rect>& screens,
                        const Rect& fallback) {
    if (screens.empty()) {
        return saved.value_or(fallback);
    }
    if (saved) {
        const Rect* best = nullptr;
        double bestArea = 0;
        for (const Rect& screen : screens) {
            const double area = IntersectionArea(*saved, screen);
            if (area > bestArea) {
                bestArea = area;
                best = &screen;
            }
        }
        if (best != nullptr) {
            return FitInside(*saved, *best);
        }
    }
    return CenterIn(fallback, screens.front());
}

}  // namespace leandoc::window_frame
