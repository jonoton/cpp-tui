#include "doctest.h"
#include "test_helpers.hpp"

using namespace cpptui;
using namespace cpptui_test;

TEST_SUITE("VTParser") {
  TEST_CASE("ASCII printable and control keys") {
    VTParser p;

    SUBCASE("Printable characters") {
      auto evs = feed_bytes(p, "Az0!");
      REQUIRE(evs.size() == 4);
      CHECK(evs[0].key == 'A');
      CHECK(evs[0].text == "A");
      CHECK_FALSE(evs[0].ctrl);
      CHECK_FALSE(evs[0].alt);
      CHECK(evs[1].key == 'z');
      CHECK(evs[2].key == '0');
      CHECK(evs[3].key == '!');
    }

    SUBCASE("Ctrl+letter and Ctrl+Space") {
      // Ctrl+A (1), Ctrl+C (3), Ctrl+Z (26), Ctrl+Space (NUL = 0)
      std::string bytes;
      bytes.push_back(1);
      bytes.push_back(3);
      bytes.push_back(26);
      bytes.push_back(0);
      auto evs = feed_bytes(p, bytes);
      REQUIRE(evs.size() == 4);

      CHECK(evs[0].ctrl);
      CHECK(evs[0].key == 'a');
      CHECK(evs[0].is_select_all());

      CHECK(evs[1].ctrl);
      CHECK(evs[1].key == 'c');
      CHECK(evs[1].is_copy());

      CHECK(evs[2].ctrl);
      CHECK(evs[2].key == 'z');
      CHECK(evs[2].is_undo());

      CHECK(evs[3].ctrl);
      CHECK(evs[3].key == ' ');
    }

    SUBCASE("Special control keys are not rewritten as Ctrl+letter") {
      // BS (8), Tab (9), LF (10), CR (13), DEL (127)
      std::string bytes = "\x08\x09\x0a\x0d\x7f";
      auto evs = feed_bytes(p, bytes);
      REQUIRE(evs.size() == 5);
      CHECK(evs[0].is_backspace());
      CHECK_FALSE(evs[0].ctrl);
      CHECK(evs[1].is_tab());
      CHECK_FALSE(evs[1].ctrl);
      CHECK(evs[2].is_enter());
      CHECK_FALSE(evs[2].ctrl);
      CHECK(evs[3].is_enter());
      CHECK_FALSE(evs[3].ctrl);
      CHECK(evs[4].is_backspace());
    }
  }

  TEST_CASE("CSI navigation, function keys, and modifiers") {
    struct Case {
      const char *seq;
      int key;
      bool shift;
      bool alt;
      bool ctrl;
    };
    const Case cases[] = {
        {"\x1b[A", 1065, false, false, false},       // Up
        {"\x1b[B", 1066, false, false, false},       // Down
        {"\x1b[C", 1067, false, false, false},       // Right
        {"\x1b[D", 1068, false, false, false},       // Left
        {"\x1b[H", 1003, false, false, false},       // Home
        {"\x1b[F", 1004, false, false, false},       // End
        {"\x1b[1~", 1003, false, false, false},      // Home alt
        {"\x1b[7~", 1003, false, false, false},      // Home rxvt
        {"\x1b[4~", 1004, false, false, false},      // End alt
        {"\x1b[8~", 1004, false, false, false},      // End rxvt
        {"\x1b[5~", 1001, false, false, false},      // PageUp
        {"\x1b[6~", 1002, false, false, false},      // PageDown
        {"\x1b[3~", 1005, false, false, false},      // Delete
        {"\x1b[2~", 1006, false, false, false},      // Insert
        {"\x1b[Z", 9, true, false, false},           // Shift+Tab
        {"\x1b[1;2A", 1065, true, false, false},     // Shift+Up
        {"\x1b[1;3C", 1067, false, true, false},     // Alt+Right
        {"\x1b[1;5D", 1068, false, false, true},     // Ctrl+Left
        {"\x1b[1;6B", 1066, true, false, true},      // Ctrl+Shift+Down
        {"\x1b[1;8H", 1003, true, true, true},       // Ctrl+Alt+Shift+Home
        {"\x1bOP", 1011, false, false, false},       // F1 (SS3)
        {"\x1bOQ", 1012, false, false, false},       // F2 (SS3)
        {"\x1bOR", 1013, false, false, false},       // F3 (SS3)
        {"\x1bOS", 1014, false, false, false},       // F4 (SS3)
        {"\x1b[15~", 1015, false, false, false},     // F5
        {"\x1b[17~", 1016, false, false, false},     // F6
        {"\x1b[18~", 1017, false, false, false},     // F7
        {"\x1b[19~", 1018, false, false, false},     // F8
        {"\x1b[20~", 1019, false, false, false},     // F9
        {"\x1b[21~", 1020, false, false, false},     // F10
        {"\x1b[23~", 1021, false, false, false},     // F11
        {"\x1b[24~", 1022, false, false, false},     // F12
    };

    for (const auto &tc : cases) {
      CAPTURE(tc.seq);
      VTParser p;
      auto evs = feed_bytes(p, tc.seq);
      REQUIRE(evs.size() == 1);
      CHECK(evs[0].type == EventType::Key);
      CHECK(evs[0].key == tc.key);
      CHECK(evs[0].shift == tc.shift);
      CHECK(evs[0].alt == tc.alt);
      CHECK(evs[0].ctrl == tc.ctrl);
      CHECK_FALSE(p.in_sequence());
    }
  }

  TEST_CASE("Escape, Alt+key, flush, and Escape followed by mouse report") {
    VTParser p;

    SUBCASE("Lone Escape flushed on timeout") {
      auto evs = feed_bytes(p, "\x1b");
      CHECK(evs.empty());
      CHECK(p.in_sequence());
      Event flushed = p.flush();
      CHECK(flushed.type == EventType::Key);
      CHECK(flushed.is_escape());
      CHECK_FALSE(flushed.alt);
      CHECK_FALSE(p.in_sequence());
    }

    SUBCASE("Alt+ASCII key") {
      auto evs = feed_bytes(p, "\x1bx");
      REQUIRE(evs.size() == 1);
      CHECK(evs[0].key == 'x');
      CHECK(evs[0].alt);
    }

    SUBCASE("Double Escape emits standalone Escape then mouse report") {
      auto evs = feed_bytes(p, "\x1b\x1b[<0;10;5M");
      REQUIRE(evs.size() == 2);
      CHECK(evs[0].type == EventType::Key);
      CHECK(evs[0].is_escape());
      CHECK_FALSE(evs[0].alt);
      CHECK(evs[1].type == EventType::Mouse);
      CHECK(evs[1].x == 9);
      CHECK(evs[1].y == 4);
      CHECK(evs[1].mouse_left());
    }

    SUBCASE("Flush during partial CSI clears parser cleanly") {
      auto evs = feed_bytes(p, "\x1b[1;");
      CHECK(evs.empty());
      CHECK(p.in_sequence());
      Event flushed = p.flush();
      CHECK(flushed.type == EventType::None);
      CHECK_FALSE(p.in_sequence());

      auto next = feed_bytes(p, "a");
      REQUIRE(next.size() == 1);
      CHECK(next[0].key == 'a');
    }

    SUBCASE("Private CSI sequences like DA responses are ignored") {
      auto evs = feed_bytes(p, "\x1b[?1;2c");
      CHECK(evs.empty());
      CHECK_FALSE(p.in_sequence());
    }
  }

  TEST_CASE("SGR and X10 mouse events") {
    VTParser p;

    SUBCASE("SGR left press and release") {
      auto evs = feed_bytes(p, "\x1b[<0;12;8M\x1b[<0;12;8m");
      REQUIRE(evs.size() == 2);
      CHECK(evs[0].type == EventType::Mouse);
      CHECK(evs[0].x == 11);
      CHECK(evs[0].y == 7);
      CHECK(evs[0].mouse_left());
      CHECK_FALSE(evs[0].mouse_release());

      CHECK(evs[1].type == EventType::Mouse);
      CHECK(evs[1].x == 11);
      CHECK(evs[1].y == 7);
      CHECK(evs[1].mouse_release());
    }

    SUBCASE("SGR hover motion, drag, modifiers, and wheel") {
      auto evs = feed_bytes(
          p, "\x1b[<35;5;6M\x1b[<32;6;6M\x1b[<64;3;4M\x1b[<65;3;4M\x1b[<20;2;2M");
      REQUIRE(evs.size() == 5);

      CHECK(evs[0].mouse_move());
      CHECK(evs[0].x == 4);
      CHECK(evs[0].y == 5);

      CHECK(evs[1].mouse_drag());
      CHECK(evs[1].mouse_left());

      CHECK(evs[2].mouse_wheel_up());
      CHECK(evs[3].mouse_wheel_down());

      // button 20 = shift(4) + ctrl(16) + left(0)
      CHECK(evs[4].shift);
      CHECK(evs[4].ctrl);
      CHECK_FALSE(evs[4].alt);
      CHECK(evs[4].mouse_left());
    }

    SUBCASE("X10 mouse press") {
      // ESC [ M (btn=0+32) (x=5+32) (y=3+32)
      std::string seq = "\x1b[M";
      seq.push_back(static_cast<char>(32 + 0));
      seq.push_back(static_cast<char>(32 + 5));
      seq.push_back(static_cast<char>(32 + 3));
      auto evs = feed_bytes(p, seq);
      REQUIRE(evs.size() == 1);
      CHECK(evs[0].type == EventType::Mouse);
      CHECK(evs[0].x == 4);
      CHECK(evs[0].y == 2);
      CHECK(evs[0].mouse_left());
    }
  }

  TEST_CASE("Bracketed paste including partial escape and timeout finish") {
    VTParser p;

    SUBCASE("Standard bracketed paste with embedded ESC") {
      auto evs = feed_bytes(p, "\x1b[200~hello\x1b[world\nline2\x1b[201~");
      REQUIRE(evs.size() == 1);
      CHECK(evs[0].type == EventType::Paste);
      CHECK(evs[0].paste_text == "hello\x1b[world\nline2");
      CHECK_FALSE(p.in_paste());
    }

    SUBCASE("flush() does not abort active paste; finish_paste() completes it") {
      auto evs = feed_bytes(p, "\x1b[200~chunk1");
      CHECK(evs.empty());
      CHECK(p.in_paste());
      CHECK(p.flush().type == EventType::None);
      CHECK(p.in_paste());

      Event finished = p.finish_paste();
      CHECK(finished.type == EventType::Paste);
      CHECK(finished.paste_text == "chunk1");
      CHECK_FALSE(p.in_paste());
    }
  }

  TEST_CASE("UTF-8 valid, Alt+UTF-8, truncated, and invalid byte rejection") {
    VTParser p;

    SUBCASE("Valid 2, 3, and 4-byte UTF-8") {
      // é (U+00E9), 中 (U+4E2D), 😀 (U+1F600)
      auto evs = feed_bytes(p, "\xC3\xA9\xE4\xB8\xAD\xF0\x9F\x98\x80");
      REQUIRE(evs.size() == 3);
      CHECK(evs[0].key == 0x00E9);
      CHECK(evs[0].text == "\xC3\xA9");
      CHECK(evs[1].key == 0x4E2D);
      CHECK(evs[1].text == "\xE4\xB8\xAD");
      CHECK(evs[2].key == 0x1F600);
      CHECK(evs[2].text == "\xF0\x9F\x98\x80");
    }

    SUBCASE("Alt + UTF-8 character") {
      auto evs = feed_bytes(p, "\x1b\xC3\xA9");
      REQUIRE(evs.size() == 1);
      CHECK(evs[0].alt);
      CHECK(evs[0].key == 0x00E9);
      CHECK(evs[0].text == "\xC3\xA9");
    }

    SUBCASE("Invalid UTF-8 lead and continuation bytes never emit negative keys") {
      // Overlong 0xC0 0xAF, stray continuation 0x80, out-of-range 0xF5/0xFF,
      // followed by valid ASCII 'X'
      auto evs = feed_bytes(p, "\xC0\xAF\x80\xBF\xC1\xF5\xFF" "X");
      REQUIRE(evs.size() == 1);
      CHECK(evs[0].type == EventType::Key);
      CHECK(evs[0].key == 'X');
      CHECK(evs[0].text == "X");
    }

    SUBCASE("Invalid UTF-8 byte after ESC is discarded cleanly") {
      auto evs = feed_bytes(p, "\x1b\x80" "A");
      REQUIRE(evs.size() == 1);
      CHECK(evs[0].key == 'A');
      CHECK_FALSE(evs[0].alt);
    }

    SUBCASE("Overlong 3-byte, surrogate, and >U+10FFFF are rejected") {
      // Overlong 3-byte for '/' (E0 80 AF), UTF-16 surrogate U+D800 (ED A0 80),
      // >U+10FFFF (F4 90 80 80), followed by 'K'
      auto evs = feed_bytes(p, "\xE0\x80\xAF\xED\xA0\x80\xF4\x90\x80\x80" "K");
      REQUIRE(evs.size() == 1);
      CHECK(evs[0].key == 'K');
    }

    SUBCASE("Truncated UTF-8 sequence recovers on next valid byte") {
      auto evs = feed_bytes(p, "\xE4\xB8" "Z");
      REQUIRE(evs.size() == 1);
      CHECK(evs[0].key == 'Z');
    }
  }
}
