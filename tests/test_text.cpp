#include "doctest.h"
#include "test_helpers.hpp"

using namespace cpptui;
using namespace cpptui_test;

TEST_SUITE("CorePrimitives") {
  TEST_CASE("Rect contains and intersect") {
    Rect a{10, 20, 30, 15};
    CHECK(a.contains(10, 20));
    CHECK(a.contains(39, 34));
    CHECK_FALSE(a.contains(9, 20));
    CHECK_FALSE(a.contains(40, 20));
    CHECK_FALSE(a.contains(10, 35));

    Rect b{25, 25, 30, 20};
    Rect inter = a.intersect(b);
    CHECK(inter.x == 25);
    CHECK(inter.y == 25);
    CHECK(inter.width == 15);
    CHECK(inter.height == 10);

    Rect disjoint{100, 100, 5, 5};
    Rect empty = a.intersect(disjoint);
    CHECK(empty.width == 0);
    CHECK(empty.height == 0);
  }

  TEST_CASE("Color equality, resolve, and contrast_color") {
    Color def1;
    Color def2;
    CHECK(def1 == def2);
    CHECK(def1.resolve(Color::Red()) == Color::Red());
    CHECK(Color::Blue().resolve(Color::Red()) == Color::Blue());
    CHECK(Color::Red() != Color::Blue());
    CHECK(Color::contrast_color(Color::Black()) == Color::White());
    CHECK(Color::contrast_color(Color::White()) == Color::Black());
  }

  TEST_CASE("TextHelper UTF-8 decoding and display widths") {
    uint32_t cp = 0;
    int len = 0;

    CHECK(TextHelper::utf8_decode_codepoint("A", 0, cp, len));
    CHECK(cp == 'A');
    CHECK(len == 1);

    CHECK(TextHelper::utf8_decode_codepoint("\xC3\xA9", 0, cp, len));
    CHECK(cp == 0x00E9);
    CHECK(len == 2);

    CHECK(TextHelper::utf8_decode_codepoint("\xE4\xB8\xAD", 0, cp, len));
    CHECK(cp == 0x4E2D);
    CHECK(len == 3);

    CHECK(TextHelper::utf8_decode_codepoint("\xF0\x9F\x98\x80", 0, cp, len));
    CHECK(cp == 0x1F600);
    CHECK(len == 4);

    // Truncated multi-byte returns false
    CHECK_FALSE(TextHelper::utf8_decode_codepoint("\xE4\xB8", 0, cp, len));
    CHECK_FALSE(TextHelper::utf8_decode_codepoint("", 0, cp, len));

    // Display widths
    CHECK(TextHelper::utf8_display_width("hello") == 5);
    CHECK(TextHelper::utf8_display_width("\xE4\xB8\xAD\xE6\x96\x87") == 4);
    CHECK(TextHelper::utf8_display_width("a\xE4\xB8\xAD" "b") == 4);
    // Combining acute accent e + U+0301 -> 1 cell
    CHECK(TextHelper::utf8_display_width("e\xCC\x81") == 1);
    // Explicit narrow icon overrides: checkmark U+2713, warning U+26A0
    CHECK(TextHelper::char_display_width(0x2713) == 1);
    CHECK(TextHelper::char_display_width(0x2717) == 1);
    CHECK(TextHelper::char_display_width(0x26A0) == 1);
    // Control chars and variation selectors are zero-width
    CHECK(TextHelper::char_display_width('\n') == 0);
    CHECK(TextHelper::char_display_width(0xFE0F) == 0);
  }

  TEST_CASE("UndoRedoHistory push, undo, redo, branch truncation, and cap") {
    UndoRedoHistory<std::string> h;
    CHECK_FALSE(h.can_undo());
    CHECK_FALSE(h.can_redo());

    h.push("s0");
    h.push("s1");
    CHECK(h.can_undo());
    CHECK_FALSE(h.can_redo());

    auto u1 = h.undo("s2");
    REQUIRE(u1.has_value());
    CHECK(*u1 == "s1");
    CHECK(h.can_redo());

    auto u2 = h.undo(*u1);
    REQUIRE(u2.has_value());
    CHECK(*u2 == "s0");
    CHECK_FALSE(h.can_undo());

    auto r1 = h.redo();
    REQUIRE(r1.has_value());
    CHECK(*r1 == "s1");

    // Pushing after undo discards the redo tail ("s2")
    h.push("s1_branch");
    CHECK_FALSE(h.can_redo());

    // Cap enforcement at MAX_HISTORY
    h.clear();
    for (size_t i = 0; i < UndoRedoHistory<std::string>::MAX_HISTORY + 25; ++i) {
      h.push("v" + std::to_string(i));
    }
    int steps = 0;
    std::string cur = "latest";
    while (auto prev = h.undo(cur)) {
      cur = *prev;
      steps++;
    }
    CHECK(steps == static_cast<int>(UndoRedoHistory<std::string>::MAX_HISTORY));
  }

  TEST_CASE("SelectionState word select, drag, and range ordering") {
    auto chars = TextHelper::prepare_text_for_render("hello world");
    SelectionState sel;
    CHECK_FALSE(sel.has_selection());

    // Double click inside "world" (index 7)
    sel.handle_mouse_press(chars, 7, 2);
    CHECK(sel.has_selection());
    int s = -1, e = -1;
    sel.get_range(s, e);
    CHECK(s == 6);
    CHECK(e == 11);

    // Triple click selects all
    sel.handle_mouse_press(chars, 2, 3);
    sel.get_range(s, e);
    CHECK(s == 0);
    CHECK(e == 11);

    sel.clear();
    CHECK_FALSE(sel.has_selection());
  }

  TEST_CASE("BrailleCanvas dot bitmasks and line drawing") {
    BrailleCanvas c(2, 2);
    CHECK(c.get_char(0, 0) == "");
    CHECK(c.get_char(-1, 0) == " ");  // out of bounds

    // Top-left dot (0,0) -> U+2801 (E2 A0 81)
    c.set_dot(0, 0);
    CHECK(c.get_char(0, 0) == "\xE2\xA0\x81");

    // Bottom-right dot of first cell (1,3) -> bit 0x80 -> U+2881 (E2 A2 81)
    c.set_dot(1, 3);
    CHECK(c.get_char(0, 0) == "\xE2\xA2\x81");

    // Draw line across second cell
    c.draw_line(2, 0, 3, 7);
    CHECK_FALSE(c.get_char(1, 0).empty());
    CHECK_FALSE(c.get_char(1, 1).empty());
  }

  TEST_CASE("Clipboard hooks isolate copy/paste from OS") {
    GlobalReset guard;
    std::string captured;
    g_clipboard_copy_hook = [&](const std::string &s) { captured = s; };
    g_clipboard_paste_hook = [&]() { return std::string("pasted-val"); };

    copy_to_clipboard("hello-clip");
    CHECK(captured == "hello-clip");
    CHECK(g_internal_clipboard == "hello-clip");
    CHECK(paste_from_clipboard() == "pasted-val");
  }
}
