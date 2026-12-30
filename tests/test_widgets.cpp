#include "doctest.h"
#include "test_helpers.hpp"

using namespace cpptui;
using namespace cpptui_test;

TEST_SUITE("Widgets") {
  TEST_CASE("Input typing, UTF-8, cursor editing, clipboard hooks, undo/redo, validation") {
    GlobalReset guard;
    auto input = std::make_shared<Input>();
    input->width = 20;
    input->height = 1;
    input->set_focus(true);

    std::string last_change;
    input->on_change = [&](const std::string &v) { last_change = v; };

    // Type "Hi" + UTF-8 "é" + "!"
    input->on_event(make_key('H'));
    input->on_event(make_key('i'));
    input->on_event(make_text_key("\xC3\xA9"));
    input->on_event(make_key('!'));
    CHECK(input->get_value() == "Hi\xC3\xA9!");
    CHECK(last_change == "Hi\xC3\xA9!");

    // Left arrow then Backspace deletes "é" cleanly as a single UTF-8 codepoint
    input->on_event(make_key(1068));  // Left
    input->on_event(make_key(127));   // Backspace
    CHECK(input->get_value() == "Hi!");

    // Home + Delete removes 'H'
    input->on_event(make_key(1003));  // Home
    input->on_event(make_key(1005));  // Delete
    CHECK(input->get_value() == "i!");

    // Undo restores previous edit
    input->on_event(make_key('z', true));
    CHECK(input->get_value() == "Hi!");

    // Redo reapplies Delete
    input->on_event(make_key('y', true));
    CHECK(input->get_value() == "i!");

    // Select All + Copy + Cut + Paste via test clipboard hooks
    std::string copied;
    g_clipboard_copy_hook = [&](const std::string &s) { copied = s; };
    g_clipboard_paste_hook = [&]() { return std::string("pasted"); };

    input->on_event(make_key('a', true));  // Ctrl+A
    input->on_event(make_key('c', true));  // Ctrl+C
    CHECK(copied == "i!");

    input->on_event(make_key('x', true));  // Ctrl+X
    CHECK(input->get_value().empty());

    input->on_event(make_key('v', true));  // Ctrl+V
    CHECK(input->get_value() == "pasted");

    // Bracketed paste event
    input->on_event(make_paste("_ok"));
    CHECK(input->get_value() == "pasted_ok");

    // Grapheme-atomic navigation and deletion on ZWJ emoji
    const std::string family =
        "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7";
    input->set_value("a" + family + "b");
    input->on_event(make_key(1068));  // Left (before 'b')
    input->on_event(make_key(127));   // Backspace deletes whole ZWJ cluster
    CHECK(input->get_value() == "ab");
    input->set_value("pasted_ok");

    // Regex validation
    input->regex_pattern = "^[a-z_]+$";
    CHECK(input->is_valid());
    input->set_value("123");
    CHECK_FALSE(input->is_valid());

    // Password masking in render output
    input->is_password = true;
    input->password_char = "*";
    Buffer buf = render_widget(input, 10, 1);
    std::string row = buffer_row_text(buf, 0);
    CHECK(row.find("***") != std::string::npos);
    CHECK(row.find("123") == std::string::npos);
  }

  TEST_CASE("TextArea multi-line editing, selection, clipboard hooks, undo/redo, paste") {
    GlobalReset guard;
    auto ta = std::make_shared<TextArea>();
    ta->width = 30;
    ta->height = 6;
    ta->set_focus(true);

    ta->set_text("hello world");
    CHECK(ta->get_text() == "hello world");

    // Move right 5 chars and hit Enter to split line
    for (int i = 0; i < 5; ++i) ta->on_event(make_key(1067));  // Right
    ta->on_event(make_key(13));  // Enter
    CHECK(ta->get_text() == "hello\n world");

    // Backspace at start of line 2 joins lines back together
    ta->on_event(make_key(127));
    CHECK(ta->get_text() == "hello world");

    // Select All + Copy + Paste via hook
    std::string copied;
    g_clipboard_copy_hook = [&](const std::string &s) { copied = s; };
    g_clipboard_paste_hook = [&]() { return std::string("line1\nline2"); };

    ta->on_event(make_key('a', true));
    CHECK(ta->has_selection());
    ta->on_event(make_key('c', true));
    CHECK(copied == "hello world");

    ta->on_event(make_key('v', true));
    CHECK(ta->get_text() == "line1\nline2");

    // Undo restores pre-paste text
    ta->on_event(make_key('z', true));
    CHECK(ta->get_text() == "hello world");

    // Bracketed paste appends at cursor
    ta->on_event(make_key(1004));  // End
    ta->on_event(make_paste("\nsecond"));
    CHECK(ta->get_text().find("second") != std::string::npos);

    // Render with line numbers
    Buffer buf = render_widget(ta, 30, 6);
    CHECK(buffer_row_text(buf, 0).find("1") != std::string::npos);
  }

  TEST_CASE("Input and TextArea keep cursor aligned on mid-line combining marks and ZWJ") {
    GlobalReset guard;

    SUBCASE("Input mid-line typing combining mark and ZWJ") {
      auto input = std::make_shared<Input>();
      input->width = 30;
      input->height = 1;
      input->set_focus(true);

      // Type 'e', combining acute U+0301, then 'X' in the middle of "abcd"
      input->set_value("abcd");
      input->on_event(make_key(KEY_LEFT));
      input->on_event(make_key(KEY_LEFT));
      input->on_event(make_key('e'));
      input->on_event(make_text_key("\xCC\x81"));
      input->on_event(make_key('X'));
      CHECK(input->get_value() == "abe\xCC\x81Xcd");

      // Type ZWJ emoji (👩 + ZWJ + 💻) then 'X' in the middle of "ab"
      input->set_value("ab");
      input->on_event(make_key(KEY_LEFT));
      input->on_event(make_text_key("\xF0\x9F\x91\xA9"));
      input->on_event(make_text_key("\xE2\x80\x8D"));
      input->on_event(make_text_key("\xF0\x9F\x92\xBB"));
      input->on_event(make_key('X'));
      CHECK(input->get_value() ==
            "a\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x92\xBBXb");
    }

    SUBCASE("Input mid-line bracketed paste and Ctrl+V paste combining mark") {
      auto input = std::make_shared<Input>();
      input->width = 30;
      input->height = 1;
      input->set_focus(true);

      // Bracketed paste of combining mark merging into existing 'e' before "cd"
      input->set_value("abecd");
      input->on_event(make_key(KEY_LEFT));
      input->on_event(make_key(KEY_LEFT));
      input->on_event(make_paste("\xCC\x81"));
      input->on_event(make_key('X'));
      CHECK(input->get_value() == "abe\xCC\x81Xcd");

      // Ctrl+V paste of combining mark merging into existing 'e' before "cd"
      g_clipboard_paste_hook = []() { return std::string("\xCC\x81"); };
      input->set_value("abecd");
      input->on_event(make_key(KEY_LEFT));
      input->on_event(make_key(KEY_LEFT));
      input->on_event(make_key('v', true));
      input->on_event(make_key('X'));
      CHECK(input->get_value() == "abe\xCC\x81Xcd");
    }

    SUBCASE("TextArea mid-line typing and pasting combining marks and ZWJ") {
      auto ta = std::make_shared<TextArea>();
      ta->width = 30;
      ta->height = 5;
      ta->set_focus(true);

      // Mid-line typing: cursor after 'b' in "abcd"
      ta->set_text("abcd");
      ta->on_event(make_key(KEY_RIGHT));
      ta->on_event(make_key(KEY_RIGHT));
      ta->on_event(make_key('e'));
      ta->on_event(make_text_key("\xCC\x81"));
      ta->on_event(make_key('X'));
      CHECK(ta->get_text() == "abe\xCC\x81Xcd");

      // Mid-line Ctrl+V paste of "e\u0301X" after 'b'
      g_clipboard_paste_hook = []() { return std::string("e\xCC\x81X"); };
      ta->set_text("abcd");
      ta->on_event(make_key(KEY_RIGHT));
      ta->on_event(make_key(KEY_RIGHT));
      ta->on_event(make_key('v', true));
      ta->on_event(make_key('Y'));
      CHECK(ta->get_text() == "abe\xCC\x81XYcd");

      // Mid-line bracketed paste of combining mark merging into existing 'e'
      ta->set_text("abecd");
      ta->on_event(make_key(KEY_RIGHT));
      ta->on_event(make_key(KEY_RIGHT));
      ta->on_event(make_key(KEY_RIGHT));
      ta->on_event(make_paste("\xCC\x81"));
      ta->on_event(make_key('X'));
      CHECK(ta->get_text() == "abe\xCC\x81Xcd");

      // Multi-line Ctrl+V paste with CRLF and combining mark
      g_clipboard_paste_hook = []() {
        return std::string("1\r\ne\xCC\x81");
      };
      ta->set_text("ab");
      ta->on_event(make_key(KEY_RIGHT));
      ta->on_event(make_key('v', true));
      ta->on_event(make_key('Z'));
      CHECK(ta->get_text() == "a1\ne\xCC\x81Zb");
    }
  }

  TEST_CASE("TextList bullet, numbered, and nested rendering") {
    GlobalReset guard;
    auto list = std::make_shared<TextList>();
    list->style = ListStyle::Numbered;
    list->add_item("First", 0);
    list->add_item("Sub", 1);
    list->add_item("Second", 0);

    Buffer buf = render_widget(list, 20, 4);
    CHECK(buffer_row_text(buf, 0).find("1. First") != std::string::npos);
    CHECK(buffer_row_text(buf, 1).find("  1. Sub") != std::string::npos);
    CHECK(buffer_row_text(buf, 2).find("2. Second") != std::string::npos);
  }

  TEST_CASE("Button, Checkbox, ToggleSwitch, RadioSet, and Slider interactions") {
    GlobalReset guard;

    SUBCASE("Button click and keyboard activate") {
      int clicks = 0;
      auto btn = std::make_shared<Button>("Go", [&]() { clicks++; });
      btn->x = 0;
      btn->y = 0;
      btn->width = 8;
      btn->height = 1;
      btn->set_focus(true);

      CHECK(btn->on_event(make_key(13)));  // Enter
      CHECK(clicks == 1);

      btn->on_event(make_mouse_move(2, 0));
      btn->on_event(make_mouse_click(2, 0));
      btn->on_event(make_mouse_release(2, 0));
      CHECK(clicks == 2);
    }

    SUBCASE("Checkbox toggles on Space and mouse click") {
      bool changed_to = false;
      auto cb = std::make_shared<Checkbox>("Agree", false);
      cb->on_change = [&](bool v) { changed_to = v; };
      cb->x = 0;
      cb->y = 0;
      cb->width = 12;
      cb->height = 1;
      cb->set_focus(true);

      CHECK_FALSE(cb->is_checked());
      cb->on_event(make_key(' '));
      CHECK(cb->is_checked());
      CHECK(changed_to);

      // Hover then click unchecks
      cb->on_event(make_mouse_move(1, 0));
      cb->on_event(make_mouse_click(1, 0));
      CHECK_FALSE(cb->is_checked());
    }

    SUBCASE("ToggleSwitch toggles state and fires callback") {
      bool state = false;
      auto sw = std::make_shared<ToggleSwitch>("Power", false);
      sw->on_change = [&](bool v) { state = v; };
      sw->set_focus(true);
      sw->on_event(make_key(' '));
      CHECK(sw->is_on);
      CHECK(state);
    }

    SUBCASE("RadioSet keyboard navigation and selection") {
      int chosen = -1;
      auto rs = std::make_shared<RadioSet>();
      rs->set_options({"One", "Two", "Three"});
      rs->on_change = [&](int idx) { chosen = idx; };
      rs->set_focus(true);

      CHECK(rs->selected_index == 0);
      rs->on_event(make_key(1066));  // Down
      CHECK(rs->selected_index == 1);
      CHECK(chosen == 1);
      rs->on_event(make_key(1066));  // Down
      CHECK(rs->selected_index == 2);
      rs->on_event(make_key(1065));  // Up
      CHECK(rs->selected_index == 1);
    }

    SUBCASE("Slider steps within min/max bounds") {
      double last = -1;
      auto sl = std::make_shared<Slider>(50.0, 0.0, 100.0);
      sl->step = 10.0;
      sl->on_change = [&](double v) { last = v; };
      sl->width = 20;
      sl->height = 1;
      sl->set_focus(true);

      sl->on_event(make_key(1067));  // Right
      CHECK(sl->value == doctest::Approx(60.0));
      CHECK(last == doctest::Approx(60.0));

      sl->value = 100.0;
      sl->on_event(make_key(1067));  // Clamped at max
      CHECK(sl->value == doctest::Approx(100.0));
    }
  }

  TEST_CASE("TableScrollable keyboard navigation, scrolling, and submit") {
    GlobalReset guard;
    auto table = std::make_shared<TableScrollable>();
    table->columns = {"ID", "Name"};
    for (int i = 0; i < 10; ++i) {
      table->add_row({std::to_string(i), "Row" + std::to_string(i)});
    }
    table->width = 24;
    table->height = 5;  // 1 header + 4 visible rows
    table->set_focus(true);

    int last_changed = -1;
    int submitted = -1;
    table->on_change = [&](int idx) { last_changed = idx; };
    table->on_submit = [&](int idx) { submitted = idx; };

    for (int i = 0; i < 6; ++i) {
      table->on_event(make_key(1066));  // Down
    }
    CHECK(table->selected_index == 6);
    CHECK(last_changed == 6);
    CHECK(table->scroll_offset >= 3);

    table->on_event(make_key(13));  // Enter
    CHECK(submitted == 6);

    Buffer buf = render_widget(table, 24, 5);
    CHECK(buffer_row_text(buf, 0).find("Name") != std::string::npos);
  }

  TEST_CASE("TablePaginated page navigation controls") {
    GlobalReset guard;
    auto table = std::make_shared<TablePaginated>();
    table->columns = {"ID"};
    table->page_size = 2;
    for (int i = 1; i <= 5; ++i) table->add_row({std::to_string(i)});
    render_widget(table, 30, 8);

    CHECK(table->current_page == 0);
    table->btn_next->set_focus(true);
    table->btn_next->on_event(make_key(13));
    CHECK(table->current_page == 1);

    table->btn_last->set_focus(true);
    table->btn_last->on_event(make_key(13));
    CHECK(table->current_page == 2);

    table->btn_first->set_focus(true);
    table->btn_first->on_event(make_key(13));
    CHECK(table->current_page == 0);
  }

  TEST_CASE("TablePaginated keyboard navigation and submit") {
    GlobalReset guard;
    auto table = std::make_shared<TablePaginated>();
    table->columns = {"ID", "Name"};
    table->auto_page_size = true;

    int last_changed = -1;
    int submitted = -1;
    table->on_change = [&](int idx) { last_changed = idx; };
    table->on_submit = [&](int idx) { submitted = idx; };

    // check empty table
    table->on_event(make_key(13));  // Enter
    CHECK(submitted == -1);

    table->on_event(make_key(1002));  // PgDown
    CHECK(last_changed == -1);

    for (int i = 0; i < 10; ++i) {
      table->add_row({std::to_string(i), "Row" + std::to_string(i)});
    }
    table->width = 24;
    table->height = 8;
    table->set_focus(true);

    table->on_event(make_mouse_click(1, 2));  // Single click
    CHECK(last_changed == 1);

    table->on_event(make_mouse_click(1, 2, 2));  // Double click
    CHECK(submitted == 1);

    for (int i = 0; i < 5; ++i) {
      table->on_event(make_key(1066));  // Down
    }
    CHECK(last_changed == 6);

    table->on_event(make_key(13));  // Enter
    CHECK(submitted == 6);

    Buffer buf = render_widget(table, 24, 5);
    CHECK(buffer_row_text(buf, 0).find("Name") != std::string::npos);
  }

  TEST_CASE("TreeView expand, collapse, and rendering") {
    GlobalReset guard;
    auto tree = std::make_shared<TreeView>();
    TreeNode root;
    root.label = "src";
    root.expanded = false;
    root.add("main.cpp");
    root.add("util.hpp");
    tree->root_nodes.push_back(root);
    tree->refresh();

    Buffer collapsed = render_widget(tree, 24, 5);
    CHECK(buffer_to_text(collapsed).find("src") != std::string::npos);
    CHECK(buffer_to_text(collapsed).find("main.cpp") == std::string::npos);

    tree->root_nodes[0].expanded = true;
    tree->refresh();
    Buffer expanded = render_widget(tree, 24, 5);
    CHECK(buffer_to_text(expanded).find("main.cpp") != std::string::npos);
    CHECK(buffer_to_text(expanded).find("util.hpp") != std::string::npos);
  }

  TEST_CASE("FileExplorer lazily loads subdirectories on expand") {
    GlobalReset guard;
    namespace fs = std::filesystem;
    const auto stamp =
        std::chrono::steady_clock::now().time_since_epoch().count();
    fs::path tmp = fs::temp_directory_path() /
                   ("cpptui_file_explorer_lazy_test_" + std::to_string(stamp));
    struct Cleanup {
      fs::path dir;
      ~Cleanup() {
        std::error_code ec;
        fs::remove_all(dir, ec);
      }
    } cleanup{tmp};

    fs::remove_all(tmp);
    fs::create_directories(tmp / "sub_a" / "nested");
    fs::create_directories(tmp / "empty_dir");
    {
      std::ofstream(tmp / "root_file.txt") << "hello";
      std::ofstream(tmp / "sub_a" / "child.txt") << "child";
      std::ofstream(tmp / "sub_a" / "nested" / "deep.txt") << "deep";
    }

    auto explorer = std::make_shared<FileExplorer>(tmp.string());
    auto tv = explorer->tree_view();
    REQUIRE(tv->root_nodes.size() == 1);
    const auto &children = tv->root_nodes[0].children;
    REQUIRE(children.size() == 3);

    // Directories (including empty_dir) sort before files, alphabetically
    CHECK(children[0].label == "empty_dir");
    CHECK(children[0].has_children);
    CHECK(children[0].children.empty());

    CHECK(children[1].label == "sub_a");
    CHECK(children[1].has_children);
    // Subdirectory must NOT be scanned until expanded
    CHECK(children[1].children.empty());

    CHECK(children[2].label == "root_file.txt");
    CHECK_FALSE(children[2].has_children);

    // Lay out and render so mouse hit-testing uses real widget coordinates.
    // Row 0: root, Row 1: empty_dir, Row 2: sub_a, Row 3: root_file.txt.
    render_widget(explorer, 40, 12);

    // Click root_file.txt with mouse (press + release) to exercise TreeView
    // button click -> set_selected_node -> refresh() without UAF.
    std::string picked;
    explorer->on_file_selected = [&](std::string p) { picked = p; };
    CHECK(explorer->on_event(make_mouse_move(4, 3)));
    CHECK(explorer->on_event(make_mouse_click(4, 3)));
    CHECK(explorer->on_event(make_mouse_release(4, 3)));
    CHECK(fs::path(picked).filename() == "root_file.txt");

    // Click sub_a with mouse (hover -> press -> release) to lazily expand it
    render_widget(explorer, 40, 12);
    CHECK(explorer->on_event(make_mouse_move(4, 2)));
    CHECK(explorer->on_event(make_mouse_click(4, 2)));
    CHECK(explorer->on_event(make_mouse_release(4, 2)));
    CHECK(tv->root_nodes[0].children[1].expanded);
    REQUIRE(tv->root_nodes[0].children[1].children.size() == 2);
    CHECK(tv->root_nodes[0].children[1].children[0].label == "nested");
    CHECK(tv->root_nodes[0].children[1].children[0].has_children);
    // Grandchild directory is still unloaded until expanded
    CHECK(tv->root_nodes[0].children[1].children[0].children.empty());
    CHECK(tv->root_nodes[0].children[1].children[1].label == "child.txt");

    // Collapse and re-expand sub_a via keyboard; children must not duplicate
    tv->set_selected_node(&tv->root_nodes[0].children[1]);
    CHECK(tv->on_event(make_key(KEY_LEFT)));
    CHECK_FALSE(tv->root_nodes[0].children[1].expanded);
    CHECK(tv->on_event(make_key(KEY_RIGHT)));
    CHECK(tv->root_nodes[0].children[1].expanded);
    CHECK(tv->root_nodes[0].children[1].children.size() == 2);

    // Selecting and activating a file via keyboard invokes on_file_selected
    picked.clear();
    tv->set_selected_node(&tv->root_nodes[0].children[1].children[1]);
    CHECK(tv->on_event(make_key(KEY_ENTER)));
    CHECK(fs::path(picked).filename() == "child.txt");

    // Refreshing while a node is selected clears selection safely (no dangling pointer)
    explorer->refresh();
    CHECK(tv->get_selected_node() == nullptr);
    render_widget(explorer, 40, 12);
  }

  TEST_CASE("ToggleSwitch and Tooltip render grapheme-aligned StyledText") {
    GlobalReset guard;

    StyledText label;
    label.colored("e\xCC\x81", Color::Green());
    label.colored("X", Color::Red());

    auto sw = std::make_shared<ToggleSwitch>(label, true);
    Buffer sw_buf = render_widget(sw, 20, 1);
    // Find 'X' cell and verify it carries Red color (not shifted by combining mark)
    bool found_sw_x = false;
    for (int cx = 0; cx < sw_buf.width(); ++cx) {
      if (sw_buf.get(cx, 0).content == "X") {
        CHECK(sw_buf.get(cx, 0).fg_color == Color::Red());
        found_sw_x = true;
      }
    }
    CHECK(found_sw_x);

    auto tip = std::make_shared<Tooltip>(label);
    tip->target = sw;
    tip->position = Tooltip::Position::Manual;
    tip->manual_x = 0;
    tip->manual_y = 0;
    tip->show();
    Buffer tip_buf = render_widget(tip, 16, 3);
    bool found_tip_x = false;
    for (int cx = 0; cx < tip_buf.width(); ++cx) {
      if (tip_buf.get(cx, 1).content == "X") {
        CHECK(tip_buf.get(cx, 1).fg_color == Color::Red());
        found_tip_x = true;
      }
    }
    CHECK(found_tip_x);
  }

  TEST_CASE("Tabs switching updates active tab and rendered content") {
    GlobalReset guard;
    auto tabs = std::make_shared<Tabs>();
    int active = -1;
    tabs->on_change = [&](int idx) { active = idx; };

    tabs->add_tab("General", std::make_shared<Label>("GeneralBody"));
    tabs->add_tab("Advanced", std::make_shared<Label>("AdvancedBody"));

    Buffer b0 = render_widget(tabs, 30, 5);
    CHECK(buffer_to_text(b0).find("GeneralBody") != std::string::npos);
    CHECK(buffer_to_text(b0).find("AdvancedBody") == std::string::npos);

    tabs->select_tab(1);
    CHECK(tabs->current_tab == 1);
    CHECK(active == 1);

    Buffer b1 = render_widget(tabs, 30, 5);
    CHECK(buffer_to_text(b1).find("AdvancedBody") != std::string::npos);
    CHECK(buffer_to_text(b1).find("GeneralBody") == std::string::npos);
  }

  TEST_CASE("Dropdown selection, callback, and placeholder rendering") {
    GlobalReset guard;
    auto dd = std::make_shared<Dropdown>();
    dd->placeholder = "Pick one";
    dd->set_options({"Alpha", "Beta", "Gamma"});

    int chosen_idx = -1;
    std::string chosen_val;
    dd->on_change = [&](int idx, std::string val) {
      chosen_idx = idx;
      chosen_val = val;
    };

    Buffer b0 = render_widget(dd, 16, 1);
    CHECK(buffer_row_text(b0, 0).find("Pick one") != std::string::npos);

    dd->make_selection(1);
    CHECK(dd->selected_index == 1);
    CHECK(chosen_idx == 1);
    CHECK(chosen_val == "Beta");

    Buffer b1 = render_widget(dd, 16, 1);
    CHECK(buffer_row_text(b1, 0).find("Beta") != std::string::npos);
  }
}
