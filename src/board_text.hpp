#pragma once

#include <string_view>

namespace ugi::detail {

// Whether a text is written as a board is. Its ranks need not have nine squares: to refuse such a
// position is up to the engine.
bool is_board_text(std::string_view text);

}  // namespace ugi::detail
