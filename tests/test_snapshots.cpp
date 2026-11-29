#include "doctest.h"
#include "test_helpers.hpp"

using namespace cpptui;
using namespace cpptui_test;

TEST_SUITE("Snapshots") {
  TEST_CASE("Nested borders with titles and labels") {
    GlobalReset guard;
    Terminal::set_utf8_override(1);

    auto outer = std::make_shared<Border>(BorderStyle::Double);
    outer->set_title("Outer Panel", Alignment::Center);

    auto row = std::make_shared<Horizontal>();
    auto left = std::make_shared<Border>(BorderStyle::Rounded);
    left->set_title("Left", Alignment::Left);
    left->add(std::make_shared<Label>("Alpha"));

    auto right = std::make_shared<Border>(BorderStyle::Single);
    right->set_title("Right", Alignment::Right);
    right->add(std::make_shared<Label>("Beta"));

    row->add(left);
    row->add(right);
    outer->add(row);

    Buffer buf = render_widget(outer, 34, 7);
    assert_buffer_snapshot("border_nested", buf);
  }

  TEST_CASE("SplitPane + Vertical dashboard layout") {
    GlobalReset guard;
    Terminal::set_utf8_override(1);

    auto root = std::make_shared<Vertical>();
    auto title = std::make_shared<Label>("Dashboard Header");
    title->fixed_height = 1;

    auto split = std::make_shared<SplitPane>();
    split->ratio = 0.4;
    split->min_size1 = 5;
    split->min_size2 = 5;

    auto nav = std::make_shared<Border>(BorderStyle::Single);
    nav->set_title("Nav", Alignment::Left);
    nav->add(std::make_shared<Label>("Items"));

    auto detail = std::make_shared<Border>(BorderStyle::Rounded);
    detail->set_title("Detail", Alignment::Center);
    detail->add(std::make_shared<Label>("Content"));

    split->set_panes(nav, detail);
    root->add(title);
    root->add(split);

    Buffer buf = render_widget(root, 36, 8);
    assert_buffer_snapshot("layout_dashboard", buf);
  }

  TEST_CASE("TablePaginated rendering") {
    GlobalReset guard;
    Terminal::set_utf8_override(1);

    auto table = std::make_shared<TablePaginated>();
    table->columns = {StyledText("ID"), StyledText("Name"),
                      StyledText("Status")};
    table->page_size = 3;
    table->add_row({"1", "Alice", "OK"});
    table->add_row({"2", "Bob", "WARN"});
    table->add_row({"3", "Carol", "OK"});
    table->add_row({"4", "Dave", "ERR"});

    Buffer buf = render_widget(table, 36, 9);
    assert_buffer_snapshot("table_paginated", buf);
  }

  TEST_CASE("Responsive layout Small vs Large breakpoints") {
    GlobalReset guard;
    Terminal::set_utf8_override(1);

    auto make_tree = []() {
      auto root = std::make_shared<Horizontal>();
      auto side = std::make_shared<Border>(BorderStyle::Single);
      side->set_title("Side", Alignment::Left);
      side->fixed_width = 12;
      side->set_responsive(false, true, true);
      side->add(std::make_shared<Label>("Menu"));

      auto main = std::make_shared<Border>(BorderStyle::Single);
      main->set_title("Main", Alignment::Center);
      main->add(std::make_shared<Label>("Body"));

      root->add(side);
      root->add(main);
      return root;
    };

    App::update_screen_size(50, 20);
    Buffer small_buf = render_widget(make_tree(), 30, 5);
    assert_buffer_snapshot("responsive_small", small_buf);

    App::update_screen_size(130, 40);
    Buffer large_buf = render_widget(make_tree(), 30, 5);
    assert_buffer_snapshot("responsive_large", large_buf);
  }

  TEST_CASE("BarChart deterministic rendering") {
    GlobalReset guard;
    Terminal::set_utf8_override(1);

    auto chart = std::make_shared<BarChart>();
    chart->show_legend = false;
    chart->show_tooltip = false;
    chart->show_values = true;
    chart->categories = {StyledText("Q1"), StyledText("Q2"), StyledText("Q3")};
    chart->add_series({10.0, 25.0, 15.0}, StyledText("Sales"), Color::Cyan());

    Buffer buf = render_widget(chart, 32, 10);
    // Verify bars were painted with the series color (bars use bg_color fills)
    int cyan_cells = 0;
    for (int y = 0; y < buf.height(); ++y) {
      for (int x = 0; x < buf.width(); ++x) {
        if (buf.get(x, y).bg_color == Color::Cyan()) cyan_cells++;
      }
    }
    CHECK(cyan_cells > 0);
    assert_buffer_snapshot("chart_bar", buf);
  }

  TEST_CASE("LineChart UTF-8 Braille vs ASCII fallback rendering") {
    GlobalReset guard;

    auto make_chart = []() {
      auto chart = std::make_shared<LineChart>();
      chart->show_legend = false;
      chart->show_tooltip = false;
      chart->min_val = 0.0;
      chart->max_val = 10.0;
      chart->add_series({0.0, 2.5, 5.0, 7.5, 10.0, 5.0, 2.0}, "Signal",
                        Color::Green(), LineChart::LineStyle::Braille);
      return chart;
    };

    Terminal::set_utf8_override(1);
    Buffer utf8_buf = render_widget(make_chart(), 32, 9);
    assert_buffer_snapshot("chart_line_utf8", utf8_buf);

    Terminal::set_utf8_override(0);
    Buffer ascii_buf = render_widget(make_chart(), 32, 9);
    assert_buffer_snapshot("chart_line_ascii", ascii_buf);
  }
}
