#include "doctest.h"
#include "test_helpers.hpp"

using namespace cpptui;
using namespace cpptui_test;

TEST_SUITE("Buffer") {
  TEST_CASE("Basic set, get, out-of-bounds, clear, and zero-size safety") {
    Buffer buf(5, 3);
    CHECK(buf.width() == 5);
    CHECK(buf.height() == 3);

    Cell c;
    c.content = "X";
    c.fg_color = Color::Red();
    c.bold = true;
    buf.set(2, 1, c);
    CHECK(buf.get(2, 1) == c);

    // Out of bounds set is ignored; get returns default empty cell
    buf.set(-1, 0, c);
    buf.set(5, 1, c);
    buf.set(0, 3, c);
    CHECK(buf.get(-1, 0).content == " ");
    CHECK(buf.get(5, 1).content == " ");

    // set_char preserves existing style
    buf.set_char(2, 1, "Y");
    CHECK(buf.get(2, 1).content == "Y");
    CHECK(buf.get(2, 1).fg_color == Color::Red());
    CHECK(buf.get(2, 1).bold);

    // Zero-size buffer and resize to 0 do not crash
    Buffer zero(0, 0);
    CHECK(zero.width() == 0);
    CHECK(zero.height() == 0);
    zero.set(0, 0, c);
    CHECK(zero.get(0, 0).content == " ");
    buf.resize(0, 0);
    CHECK(buf.width() == 0);
    CHECK(buf.height() == 0);
  }

  TEST_CASE("Clip stack intersection, negative rects, push_full_clip, unbalanced pop") {
    Buffer buf(10, 6);

    // Unbalanced pop never removes the root clip
    buf.pop_clip();
    buf.pop_clip();
    Rect root = buf.current_clip();
    CHECK(root.x == 0);
    CHECK(root.y == 0);
    CHECK(root.width == 10);
    CHECK(root.height == 6);

    // Nested intersection clips writes
    buf.push_clip({2, 1, 5, 4});  // [2..6] x [1..4]
    buf.push_clip({4, 2, 5, 4});  // intersects to [4..6] x [2..4]
    Rect cur = buf.current_clip();
    CHECK(cur.x == 4);
    CHECK(cur.y == 2);
    CHECK(cur.width == 3);
    CHECK(cur.height == 3);

    buf.set_char(3, 2, "A");  // clipped out
    buf.set_char(4, 2, "B");  // inside
    buf.set_char(7, 2, "C");  // clipped out
    CHECK(buf.get(3, 2).content == " ");
    CHECK(buf.get(4, 2).content == "B");
    CHECK(buf.get(7, 2).content == " ");

    // push_full_clip bypasses parent clip (used by overlays/notifications)
    buf.push_full_clip();
    buf.set_char(0, 0, "O");
    CHECK(buf.get(0, 0).content == "O");
    buf.pop_clip();

    // Negative / disjoint clip results in empty clip that blocks writes
    buf.push_clip({-10, -10, 5, 5});
    CHECK(buf.current_clip().width == 0);
    buf.set_char(4, 3, "Z");
    CHECK(buf.get(4, 3).content == " ");

    buf.pop_clip();
    buf.pop_clip();
    buf.pop_clip();
    CHECK(buf.current_clip().width == 10);
  }

  TEST_CASE("render_utf8_text handles ASCII, CJK wide skip cells, and max_width") {
    Buffer buf(10, 2);

    // Wide CJK chars "中" (2 cells) + "A" (1 cell)
    int written = render_utf8_text(buf, "\xE4\xB8\xAD" "A", 1, 0, 10,
                                   Color::Green(), Color::Black(), true, false,
                                   false);
    CHECK(written == 3);
    CHECK(buf.get(1, 0).content == "\xE4\xB8\xAD");
    CHECK(buf.get(1, 0).fg_color == Color::Green());
    CHECK(buf.get(1, 0).bold);
    // Trailing placeholder cell has empty content and preserves background
    CHECK(buf.get(2, 0).content == "");
    CHECK(buf.get(2, 0).bg_color == Color::Black());
    CHECK(buf.get(3, 0).content == "A");

    // Truncation by max_width
    int trunc = render_utf8_text(buf, "abcdef", 0, 1, 3, Color::White(),
                                 Color::Black(), false, false, false);
    CHECK(trunc == 3);
    CHECK(buffer_row_text(buf, 1).substr(0, 4) == "abc ");

    // ZWJ family emoji occupies 1 cell + 1 skip cell, combining accent stays in 1 cell
    Buffer gbuf(10, 1);
    const std::string family =
        "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7";
    int gw = render_utf8_text(gbuf, family + "e\xCC\x81" "!", 0, 0, 10,
                              Color::White(), Color::Black(), false, false,
                              false);
    CHECK(gw == 4);
    CHECK(gbuf.get(0, 0).content == family);
    CHECK(gbuf.get(1, 0).content == "");
    CHECK(gbuf.get(2, 0).content == "e\xCC\x81");
    CHECK(gbuf.get(3, 0).content == "!");
  }

  TEST_CASE("Terminal::getSize is safe without a TTY and honors COLUMNS/LINES") {
    auto sz = Terminal::getSize();
    CHECK(sz.first >= 0);
    CHECK(sz.second >= 0);

#ifndef _WIN32
    if (!isatty(STDOUT_FILENO)) {
      auto save_env = [](const char *name) -> std::optional<std::string> {
        const char *val = std::getenv(name);
        if (!val) return std::nullopt;
        return std::string(val);
      };
      struct EnvRestore {
        std::optional<std::string> cols;
        std::optional<std::string> lines;
        ~EnvRestore() {
          if (cols) {
            setenv("COLUMNS", cols->c_str(), 1);
          } else {
            unsetenv("COLUMNS");
          }
          if (lines) {
            setenv("LINES", lines->c_str(), 1);
          } else {
            unsetenv("LINES");
          }
        }
      } restore{save_env("COLUMNS"), save_env("LINES")};

      setenv("COLUMNS", "137", 1);
      setenv("LINES", "42", 1);
      auto env_sz = Terminal::getSize();
      CHECK(env_sz.first == 137);
      CHECK(env_sz.second == 42);
    }
#endif
  }
}
