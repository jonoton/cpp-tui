#pragma once

#include <string>
#include <vector>

#include "cpptui.hpp"

namespace cpptui_test {

using namespace cpptui;

/// Accessor for protected Widget::focused_widget_ static state in tests.
struct WidgetTestAccess : Widget {
  void render(Buffer &) override {}
  static Widget *current_focused() { return Widget::focused_widget_; }
  static void clear_focus() {
    if (Widget::focused_widget_) {
      Widget::focused_widget_->set_focus(false);
    }
    Widget::focused_widget_ = nullptr;
  }
};

/// RAII fixture that resets all library global state before and after each test.
struct GlobalReset {
  GlobalReset() { reset(); }
  ~GlobalReset() { reset(); }

  static void reset() {
    WidgetTestAccess::clear_focus();
    Theme::set_theme(Theme::Dark());
    g_screen_size = ScreenSize::Large;
    g_screen_height_cat = ScreenHeight::Large;
    g_internal_clipboard.clear();
    g_clipboard_copy_hook = nullptr;
    g_clipboard_paste_hook = nullptr;
    quit_app = nullptr;
    g_resize_pending = 0;
    Terminal::clear_utf8_override();
  }
};

constexpr int KEY_ENTER = 13;
constexpr int KEY_BACKSPACE = 127;
constexpr int KEY_HOME = 1003;
constexpr int KEY_END = 1004;
constexpr int KEY_DELETE = 1005;
constexpr int KEY_UP = 1065;
constexpr int KEY_DOWN = 1066;
constexpr int KEY_RIGHT = 1067;
constexpr int KEY_LEFT = 1068;

inline Event make_key(int key, bool ctrl = false, bool alt = false,
                      bool shift = false) {
  Event e;
  e.type = EventType::Key;
  e.key = key;
  e.ctrl = ctrl;
  e.alt = alt;
  e.shift = shift;
  if (!ctrl && !alt && key >= 32 && key < 127) {
    e.text = std::string(1, static_cast<char>(key));
  }
  return e;
}

inline Event make_text_key(const std::string &utf8_char, int codepoint = 0) {
  Event e;
  e.type = EventType::Key;
  e.text = utf8_char;
  if (codepoint != 0) {
    e.key = codepoint;
  } else if (!utf8_char.empty()) {
    uint32_t cp = 0;
    int len = 0;
    if (TextHelper::utf8_decode_codepoint(utf8_char, 0, cp, len)) {
      e.key = static_cast<int>(cp);
    }
  }
  return e;
}

inline Event make_paste(const std::string &text) {
  Event e;
  e.type = EventType::Paste;
  e.paste_text = text;
  return e;
}

inline Event make_mouse(int x, int y, int button, int click_count = 1,
                        bool ctrl = false, bool alt = false,
                        bool shift = false) {
  Event e;
  e.type = EventType::Mouse;
  e.x = x;
  e.y = y;
  e.button = button;
  e.click_count = click_count;
  e.ctrl = ctrl;
  e.alt = alt;
  e.shift = shift;
  return e;
}

inline Event make_mouse_click(int x, int y, int click_count = 1) {
  return make_mouse(x, y, 0, click_count);
}

inline Event make_mouse_release(int x, int y) { return make_mouse(x, y, 3, 0); }

inline Event make_mouse_drag(int x, int y) { return make_mouse(x, y, 32, 0); }

inline Event make_mouse_move(int x, int y) { return make_mouse(x, y, 35, 0); }

inline Event make_wheel_up(int x, int y) { return make_mouse(x, y, 64, 0); }

inline Event make_wheel_down(int x, int y) { return make_mouse(x, y, 65, 0); }

/// Feed raw bytes through VTParser and collect all non-None events.
inline std::vector<Event> feed_bytes(VTParser &parser,
                                     const std::string &bytes) {
  std::vector<Event> out;
  for (char c : bytes) {
    Event ev = parser.process(c);
    if (ev.type != EventType::None) {
      out.push_back(std::move(ev));
    }
  }
  return out;
}

/// Extract a single row of a Buffer as plain UTF-8 text (skipping empty
/// trailing placeholder cells created by wide characters).
inline std::string buffer_row_text(const Buffer &buf, int y) {
  std::string line;
  if (y < 0 || y >= buf.height()) return line;
  for (int x = 0; x < buf.width(); ++x) {
    const std::string &content = buf.get(x, y).content;
    if (!content.empty()) {
      line += content;
    }
  }
  return line;
}

/// Serialize an entire Buffer into newline-separated UTF-8 text lines.
inline std::string buffer_to_text(const Buffer &buf) {
  std::string out;
  for (int y = 0; y < buf.height(); ++y) {
    if (y > 0) out += '\n';
    out += buffer_row_text(buf, y);
  }
  return out;
}

/// Helper to lay out and render a root widget into a freshly cleared Buffer.
inline Buffer render_widget(const std::shared_ptr<Widget> &root, int width,
                            int height) {
  Buffer buf(width, height);
  Cell bg;
  bg.bg_color = Theme::current().background;
  bg.fg_color = Theme::current().foreground;
  buf.clear(bg);
  if (root) {
    root->x = 0;
    root->y = 0;
    root->width = width;
    root->height = height;
    if (auto cont = std::dynamic_pointer_cast<Container>(root)) {
      cont->layout();
    }
    root->render(buf);
  }
  return buf;
}

}  // namespace cpptui_test
