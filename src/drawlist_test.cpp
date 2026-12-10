// Tests for the draw list. No framework, no Windows, no GPU: the list is plain
// data, so the test builds one and asks it questions. Exit code 0 means every
// check passed.

#include "drawlist.h"

#include <cstdio>

namespace {

int gFailures = 0;

void check(bool condition, const char* name)
{
    if (condition) {
        std::printf("  ok   %s\n", name);
        return;
    }
    ++gFailures;
    std::printf("  FAIL %s\n", name);
}

void testInside()
{
    const draw::Rect box{ 10.f, 20.f, 100.f, 40.f };

    check(draw::inside(box, 60.f, 40.f), "inside: a point in the middle is hot");
    check(draw::inside(box, 10.f, 20.f), "inside: the top left corner is hot");
    check(draw::inside(box, 109.9f, 59.9f), "inside: the last point inside is hot");
    check(!draw::inside(box, 110.f, 40.f), "inside: the far edge belongs to the next pixel");
    check(!draw::inside(box, 60.f, 60.f), "inside: the bottom edge belongs to the next pixel");
    check(!draw::inside(box, 9.9f, 40.f), "inside: one pixel left is cold");
    check(!draw::inside(box, 60.f, 60.1f), "inside: one pixel below is cold");
    check(!draw::inside(box, 111.f, 40.f), "inside: past the right edge is cold");

    // A control with no area cannot be clicked. Without this rule a zero-width
    // rect at the mouse position reported a click on nothing.
    const draw::Rect flat{ 10.f, 20.f, 0.f, 40.f };
    check(!draw::inside(flat, 10.f, 30.f), "inside: zero width is cold");
    const draw::Rect thin{ 10.f, 20.f, 100.f, 0.f };
    check(!draw::inside(thin, 50.f, 20.f), "inside: zero height is cold");

    // A rect built from two corners in the wrong order has no area either. It
    // used to swallow every point to its left.
    const draw::Rect flipped{ 110.f, 60.f, -100.f, -40.f };
    check(!draw::inside(flipped, 60.f, 40.f), "inside: negative size is cold");

    // Two rows that touch share no point. The far edge belongs to the next
    // row, so one click on that edge cannot flip both rows. This used to
    // happen in the menu: the edge between "ESP master" and "Boxes" was
    // inside both rows, and one click flipped both settings.
    const draw::Rect first{ 0.f, 100.f, 200.f, 34.f };
    const draw::Rect second{ 0.f, 134.f, 200.f, 34.f };
    check(draw::inside(first, 100.f, 133.9f), "adjacent: a point inside the first row is hot");
    check(!draw::inside(first, 100.f, 134.f), "adjacent: the shared edge is not in the first row");
    check(draw::inside(second, 100.f, 134.f), "adjacent: the shared edge belongs to the second row");
}

void testClear()
{
    draw::List list;
    list.rects.push_back(draw::Rect{ 0.f, 0.f, 10.f, 10.f });
    list.lines.push_back(draw::Line{ 0.f, 0.f, 1.f, 1.f, 1.f, draw::rgba(255, 0, 0) });
    list.circles.push_back(draw::Circle{ 5.f, 5.f, 2.f, draw::rgba(0, 255, 0), true });
    list.texts.push_back(draw::Text{ 1.f, 2.f, 15.f, "score", draw::rgba(255, 255, 255) });

    check(list.rects.size() == 1 && list.lines.size() == 1
            && list.circles.size() == 1 && list.texts.size() == 1,
        "list: holds one of each primitive");

    list.clear();
    check(list.rects.empty() && list.lines.empty()
            && list.circles.empty() && list.texts.empty(),
        "list: clear drops every primitive");
}

void testDefaults()
{
    const draw::Rect rect;
    check(rect.w == 0.f && rect.h == 0.f && rect.radius == 0.f,
        "defaults: a fresh rect has no area");
    check(rect.fill.a == 0 && rect.stroke.a == 0,
        "defaults: a fresh rect paints nothing");

    const draw::Text text;
    check(text.size == 15.f && !text.bold && text.text.empty(),
        "defaults: a fresh text is 15 px, regular and empty");

    const draw::Circle dot;
    check(dot.filled, "defaults: a fresh circle is filled");

    check(draw::rgba(1, 2, 3).a == 255, "defaults: rgba is opaque unless told otherwise");
    check(draw::rgba(1, 2, 3, 128).a == 128, "defaults: rgba keeps the alpha it is given");
}

} // namespace

int main()
{
    std::printf("draw list\n");
    testInside();
    testClear();
    testDefaults();
    if (gFailures == 0) {
        std::printf("draw list: all checks passed\n");
        return 0;
    }
    std::printf("draw list: %d failed\n", gFailures);
    return 1;
}
