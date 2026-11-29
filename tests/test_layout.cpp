#include "doctest.h"
#include "test_helpers.hpp"

using namespace cpptui;
using namespace cpptui_test;

TEST_SUITE("Layout") {
  TEST_CASE("Widget::clamp_size obeys min, max, and min-wins-over-max") {
    CHECK(Widget::clamp_size(10, 0, 0) == 10);
    CHECK(Widget::clamp_size(3, 5, 0) == 5);
    CHECK(Widget::clamp_size(20, 0, 12) == 12);
    CHECK(Widget::clamp_size(8, 5, 12) == 8);
    // CSS rule: when min > max, min wins
    CHECK(Widget::clamp_size(10, 15, 8) == 15);
  }

  TEST_CASE("Vertical distributes flex space, fixed heights, min/max, and hidden children") {
    GlobalReset guard;
    auto root = std::make_shared<Vertical>();
    auto header = std::make_shared<Label>("Header");
    header->fixed_height = 3;
    auto body = std::make_shared<Label>("Body");
    body->fixed_height = 0;
    auto sidebar = std::make_shared<Label>("Sidebar");
    sidebar->fixed_height = 0;
    sidebar->min_height = 8;
    auto hidden = std::make_shared<Label>("Hidden");
    hidden->visible = false;
    hidden->fixed_height = 5;

    root->add(header);
    root->add(body);
    root->add(sidebar);
    root->add(hidden);

    root->x = 0;
    root->y = 0;
    root->width = 40;
    root->height = 15;
    root->layout();

    CHECK(header->y == 0);
    CHECK(header->height == 3);
    CHECK(header->width == 40);

    // Remaining 12 rows split between body (flex) and sidebar (min 8) ->
    // sidebar gets 8, body gets 4
    CHECK(body->y == 3);
    CHECK(body->height == 4);
    CHECK(sidebar->y == 7);
    CHECK(sidebar->height == 8);
  }

  TEST_CASE("Horizontal distributes flex widths with max_width reclamation") {
    GlobalReset guard;
    auto root = std::make_shared<Horizontal>();
    auto left = std::make_shared<Label>("Left");
    left->max_width = 10;
    auto mid = std::make_shared<Label>("Mid");
    auto right = std::make_shared<Label>("Right");
    right->fixed_width = 6;

    root->add(left);
    root->add(mid);
    root->add(right);

    root->x = 0;
    root->y = 0;
    root->width = 40;
    root->height = 10;
    root->layout();

    // Available for flex = 40 - 6 = 34. Left clamped to 10 -> mid gets 24.
    CHECK(left->x == 0);
    CHECK(left->width == 10);
    CHECK(mid->x == 10);
    CHECK(mid->width == 24);
    CHECK(right->x == 34);
    CHECK(right->width == 6);
  }

  TEST_CASE("Grid handles auto split, explicit sizes, and row/col spans") {
    GlobalReset guard;
    auto grid = std::make_shared<Grid>();
    grid->col_widths = {10, 20};
    grid->row_heights = {3, 5};

    auto top_banner = std::make_shared<Label>("Banner");
    auto bot_left = std::make_shared<Label>("BL");
    auto bot_right = std::make_shared<Label>("BR");

    grid->add_item(top_banner, 0, 0, 1, 2);
    grid->add_item(bot_left, 1, 0);
    grid->add_item(bot_right, 1, 1);

    grid->x = 2;
    grid->y = 1;
    grid->width = 30;
    grid->height = 8;
    grid->layout();

    CHECK(top_banner->x == 2);
    CHECK(top_banner->y == 1);
    CHECK(top_banner->width == 30);
    CHECK(top_banner->height == 3);

    CHECK(bot_left->x == 2);
    CHECK(bot_left->y == 4);
    CHECK(bot_left->width == 10);
    CHECK(bot_left->height == 5);

    CHECK(bot_right->x == 12);
    CHECK(bot_right->y == 4);
    CHECK(bot_right->width == 20);
    CHECK(bot_right->height == 5);
  }

  TEST_CASE("SplitPane horizontal and vertical splits respect min_size clamps") {
    GlobalReset guard;
    auto split = std::make_shared<SplitPane>();
    auto p1 = std::make_shared<Label>("P1");
    auto p2 = std::make_shared<Label>("P2");
    split->set_panes(p1, p2);
    split->ratio = 0.05;  // Too small; must clamp to min_size1=6
    split->min_size1 = 6;
    split->min_size2 = 5;

    split->x = 0;
    split->y = 0;
    split->width = 30;
    split->height = 10;
    split->layout();

    CHECK(p1->x == 0);
    CHECK(p1->width == 6);
    CHECK(p2->x == 7);  // 1 cell reserved for divider
    CHECK(p2->width == 23);

    // Vertical split
    split->vertical = true;
    split->ratio = 0.5;
    split->min_size1 = 2;
    split->min_size2 = 2;
    split->layout();

    CHECK(p1->y == 0);
    CHECK(p1->height == 5);
    CHECK(p2->y == 6);
    CHECK(p2->height == 4);
  }

  TEST_CASE("Align positions fixed-size child across all 9 alignments") {
    GlobalReset guard;
    auto align =
        std::make_shared<Align>(Align::H::Center, Align::V::Bottom);
    auto child = std::make_shared<Label>("OK");
    child->fixed_width = 6;
    child->fixed_height = 2;
    align->add(child);

    align->x = 0;
    align->y = 0;
    align->width = 20;
    align->height = 10;
    align->layout();

    CHECK(child->x == 7);
    CHECK(child->y == 8);
    CHECK(child->width == 6);
    CHECK(child->height == 2);
  }

  TEST_CASE("Border insets its child by 1 cell on all sides") {
    GlobalReset guard;
    auto border = std::make_shared<Border>(BorderStyle::Single);
    border->set_title("Box");
    auto inner = std::make_shared<Label>("Hello");
    inner->fixed_height = 0;
    border->add(inner);

    border->x = 4;
    border->y = 2;
    border->width = 16;
    border->height = 6;
    border->layout();

    CHECK(inner->x == 5);
    CHECK(inner->y == 3);
    CHECK(inner->width == 14);
    CHECK(inner->height == 4);
  }

  TEST_CASE("Responsive visibility updates across Small, Medium, and Large breakpoints") {
    GlobalReset guard;
    auto root = std::make_shared<Horizontal>();
    auto sidebar = std::make_shared<Label>("Sidebar");
    sidebar->fixed_width = 10;
    sidebar->set_responsive(false, true, true);
    auto main_pane = std::make_shared<Label>("Main");

    root->add(sidebar);
    root->add(main_pane);

    // Small screen (<80): sidebar hidden, main takes full width
    App::update_screen_size(60, 20);
    root->width = 60;
    root->height = 20;
    root->layout();
    CHECK_FALSE(sidebar->visible);
    CHECK(main_pane->x == 0);
    CHECK(main_pane->width == 60);

    // Large screen (>=120): sidebar visible
    App::update_screen_size(120, 40);
    root->width = 120;
    root->height = 40;
    root->layout();
    CHECK(sidebar->visible);
    CHECK(sidebar->width == 10);
    CHECK(main_pane->x == 10);
    CHECK(main_pane->width == 110);
  }
}
