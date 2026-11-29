#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>

#include "cpptui.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  cpptui::VTParser parser;
  for (size_t i = 0; i < size; ++i) {
    cpptui::Event ev = parser.process(static_cast<char>(data[i]));
    if (ev.type == cpptui::EventType::Key && ev.key < 0) {
      std::abort();
    }
  }
  (void)parser.finish_paste();
  (void)parser.flush();

  std::string text(reinterpret_cast<const char *>(data), size);
  int w = cpptui::TextHelper::utf8_display_width(text);
  if (w < 0) std::abort();
  auto chars = cpptui::TextHelper::prepare_text_for_render(text);
  (void)chars;

  return 0;
}
