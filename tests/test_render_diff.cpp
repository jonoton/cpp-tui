#include "doctest.h"
#include "test_helpers.hpp"

using namespace cpptui;
using namespace cpptui_test;

TEST_SUITE("TerminalDiffBuffers") {
  TEST_CASE("Identical buffers emit only final attribute reset") {
    Buffer a(6, 3);
    Buffer b(6, 3);
    CHECK(Terminal::diff_buffers(a, b) == "\033[0m");

    Buffer zero_a(0, 0);
    Buffer zero_b(0, 0);
    CHECK(Terminal::diff_buffers(zero_a, zero_b) == "\033[0m");
  }

  TEST_CASE("Cursor movement elision on consecutive cells vs gaps") {
    Buffer prev(8, 2);
    Buffer cur(8, 2);
    cur.set_char(1, 0, "H");
    cur.set_char(2, 0, "i");
    cur.set_char(5, 1, "!");

    std::string out = Terminal::diff_buffers(cur, prev);
    // Single cursor move to row 1 col 2 (1-based) for "Hi", then move to row 2
    // col 6 for "!"
    CHECK(out == "\033[1;2HHi\033[2;6H!\033[0m");
  }

  TEST_CASE("SGR attribute state reuse and reset transitions") {
    Buffer prev(4, 1);
    Buffer cur(4, 1);

    Cell styled;
    styled.content = "A";
    styled.fg_color = Color(10, 20, 30);
    styled.bg_color = Color(40, 50, 60);
    styled.bold = true;
    styled.italic = true;
    styled.underline = true;

    Cell same_style = styled;
    same_style.content = "B";

    Cell plain;
    plain.content = "C";

    cur.set(0, 0, styled);
    cur.set(1, 0, same_style);
    cur.set(2, 0, plain);

    std::string out = Terminal::diff_buffers(cur, prev);
    // "B" must NOT re-emit fg/bg/bold/italic/underline; "C" must reset each
    CHECK(out ==
          "\033[1;1H"
          "\033[38;2;10;20;30m\033[48;2;40;50;60m\033[1m\033[3m\033[4m"
          "AB"
          "\033[39m\033[49m\033[22m\033[23m\033[24m"
          "C"
          "\033[0m");
  }

  TEST_CASE("Wide characters advance cursor by 2 and skip placeholder cell") {
    Buffer prev(6, 1);
    Buffer cur(6, 1);

    render_utf8_text(cur, "\xE4\xB8\xAD" "X", 0, 0, 6, Color(), Color(), false,
                     false, false);

    std::string out = Terminal::diff_buffers(cur, prev);
    // "中" is width 2 at (0,0), placeholder at (1,0) is skipped, and "X" at
    // (2,0) continues directly without an extra cursor move!
    CHECK(out == "\033[1;1H\xE4\xB8\xADX\033[0m");
  }

  TEST_CASE("Wide character overwritten by two narrow characters emits both") {
    Buffer prev(4, 1);
    render_utf8_text(prev, "\xE4\xB8\xAD", 0, 0, 4, Color(), Color(), false,
                     false, false);

    Buffer cur(4, 1);
    cur.set_char(0, 0, "a");
    cur.set_char(1, 0, "b");

    std::string out = Terminal::diff_buffers(cur, prev);
    CHECK(out == "\033[1;1Hab\033[0m");
  }

  TEST_CASE("Wide character in last column does not read out of bounds") {
    Buffer prev(3, 1);
    Buffer cur(3, 1);
    Cell wide;
    wide.content = "\xE4\xB8\xAD";
    cur.set(2, 0, wide);

    std::string out = Terminal::diff_buffers(cur, prev);
    CHECK(out == "\033[1;3H\xE4\xB8\xAD\033[0m");
  }

  TEST_CASE("Changed wide-char continuation cell does not drift cursor for next column") {
    Buffer prev(4, 1);
    render_utf8_text(prev, "\xE4\xB8\xAD" "A", 0, 0, 4, Color(), Color(), false,
                     false, false);

    Buffer cur = prev;
    // Mutate only the skip cell's background while leaving lead cell unchanged,
    // and change the adjacent cell at x=2 to 'B'.
    Cell skip = cur.get(1, 0);
    skip.bg_color = Color::Red();
    cur.set(1, 0, skip);
    cur.set_char(2, 0, "B");

    std::string out = Terminal::diff_buffers(cur, prev);
    // Must explicitly position cursor at column 3 (1-based) for 'B' instead of
    // drifting after emitting 0 bytes at column 2.
    CHECK(out == "\033[1;3HB\033[0m");
  }
}
