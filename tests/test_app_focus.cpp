#include "doctest.h"
#include "test_helpers.hpp"

using namespace cpptui;
using namespace cpptui_test;

TEST_SUITE("AppFocus") {
  TEST_CASE("Initial focus and Tab/Shift+Tab cycle skip hidden, zero-size, and non-tab-stop widgets") {
    GlobalReset guard;
    App app;

    auto root = std::make_shared<Vertical>();
    auto hidden_in = std::make_shared<Input>();
    hidden_in->visible = false;

    auto no_tab_border = std::make_shared<Border>(BorderStyle::Single);
    // Border has focusable=true, tab_stop=false

    auto in1 = std::make_shared<Input>();
    auto btn1 = std::make_shared<Button>("OK", []() {});
    auto in2 = std::make_shared<Input>();

    root->add(hidden_in);
    root->add(no_tab_border);
    root->add(in1);
    root->add(btn1);
    root->add(in2);

    // Lay out so visible widgets have non-zero width & height
    root->width = 30;
    root->height = 10;
    root->layout();

    app.set_initial_focus(root);
    CHECK(app.focused_widget() == in1);
    CHECK(in1->has_focus());
    CHECK(WidgetTestAccess::current_focused() == in1.get());

    // Forward Tab cycles: in1 -> btn1 -> in2 -> in1
    app.focus_next(root);
    CHECK(app.focused_widget() == btn1);
    CHECK(btn1->has_focus());
    CHECK_FALSE(in1->has_focus());
    CHECK(WidgetTestAccess::current_focused() == btn1.get());

    app.focus_next(root);
    CHECK(app.focused_widget() == in2);
    CHECK(WidgetTestAccess::current_focused() == in2.get());

    app.focus_next(root);
    CHECK(app.focused_widget() == in1);

    // Backward Shift+Tab wraps: in1 -> in2 -> btn1
    app.focus_prev(root);
    CHECK(app.focused_widget() == in2);
    CHECK(WidgetTestAccess::current_focused() == in2.get());

    app.focus_prev(root);
    CHECK(app.focused_widget() == btn1);
    CHECK(WidgetTestAccess::current_focused() == btn1.get());
  }

  TEST_CASE("Dialog focus stack steals and restores focus across nested dialogs") {
    GlobalReset guard;
    App app;

    auto root = std::make_shared<Vertical>();
    auto root_in = std::make_shared<Input>();
    auto root_btn = std::make_shared<Button>("Open", []() {});
    root->add(root_in);
    root->add(root_btn);
    root->width = 40;
    root->height = 12;
    root->layout();

    app.set_initial_focus(root);
    app.focus_next(root);  // Focus root_btn
    REQUIRE(app.focused_widget() == root_btn);

    // Dialog 1 with two focusable buttons
    auto d1 = std::make_shared<Dialog>(&app);
    d1->fixed_width = 24;
    d1->fixed_height = 6;
    auto d1_row = std::make_shared<Vertical>();
    auto d1_ok = std::make_shared<Button>("D1 OK", []() {});
    auto d1_cancel = std::make_shared<Button>("D1 Cancel", []() {});
    d1_row->add(d1_ok);
    d1_row->add(d1_cancel);
    d1->add(d1_row);

    app.open_dialog(d1, 2, 2);
    d1->width = 24;
    d1->height = 6;
    d1->layout();

    CHECK(app.sync_dialog_focus());
    CHECK(app.focused_widget() == d1_ok);
    CHECK(d1_ok->has_focus());
    CHECK_FALSE(root_btn->has_focus());
    CHECK(WidgetTestAccess::current_focused() == d1_ok.get());

    // Tab stays trapped inside Dialog 1
    app.focus_next(root);
    CHECK(app.focused_widget() == d1_cancel);
    app.focus_next(root);
    CHECK(app.focused_widget() == d1_ok);

    // Nested Dialog 2
    auto d2 = std::make_shared<Dialog>(&app);
    d2->fixed_width = 18;
    d2->fixed_height = 5;
    auto d2_btn = std::make_shared<Button>("D2 Confirm", []() {});
    d2->add(d2_btn);

    app.open_dialog(d2, 4, 3);
    d2->width = 18;
    d2->height = 5;
    d2->layout();

    CHECK(app.sync_dialog_focus());
    CHECK(app.focused_widget() == d2_btn);
    CHECK(WidgetTestAccess::current_focused() == d2_btn.get());

    // Close Dialog 2 -> restores Dialog 1's focused widget (d1_ok)
    app.close_dialog(d2);
    CHECK(app.sync_dialog_focus());
    CHECK(app.focused_widget() == d1_ok);
    CHECK(d1_ok->has_focus());
    CHECK(WidgetTestAccess::current_focused() == d1_ok.get());

    // Close Dialog 1 -> restores root_btn
    app.close_dialog(d1);
    CHECK(app.sync_dialog_focus());
    CHECK(app.focused_widget() == root_btn);
    CHECK(root_btn->has_focus());
    CHECK(WidgetTestAccess::current_focused() == root_btn.get());
  }

  TEST_CASE("Dialog with steal_focus=false keeps existing focus") {
    GlobalReset guard;
    App app;

    auto root = std::make_shared<Vertical>();
    auto in = std::make_shared<Input>();
    root->add(in);
    root->width = 20;
    root->height = 5;
    root->layout();

    app.set_initial_focus(root);
    REQUIRE(app.focused_widget() == in);

    auto toast_dialog = std::make_shared<Dialog>(&app);
    toast_dialog->steal_focus = false;
    auto d_btn = std::make_shared<Button>("X", []() {});
    toast_dialog->add(d_btn);

    app.open_dialog(toast_dialog, 1, 1);
    toast_dialog->width = 12;
    toast_dialog->height = 4;
    toast_dialog->layout();

    CHECK(app.sync_dialog_focus());
    CHECK(app.focused_widget() == in);
    CHECK(in->has_focus());
    CHECK(WidgetTestAccess::current_focused() == in.get());
  }

  TEST_CASE("hit_test_widget respects clipping, visibility, and only_focusable") {
    GlobalReset guard;
    App app;

    auto root = std::make_shared<Horizontal>();
    auto spacer = std::make_shared<HorizontalSpacer>(10);
    auto btn = std::make_shared<Button>("Click", []() {});
    btn->fixed_width = 10;
    root->add(spacer);
    root->add(btn);

    root->width = 20;
    root->height = 3;
    root->layout();

    CHECK(app.hit_test_widget(root, 2, 0, false) == spacer);
    CHECK(app.hit_test_widget(root, 2, 0, true) == nullptr);
    CHECK(app.hit_test_widget(root, 12, 0, true) == btn);
    CHECK(app.hit_test_widget(root, 25, 0, false) == nullptr);
  }
}
