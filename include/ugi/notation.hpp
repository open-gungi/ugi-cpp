// Moves and boards as text, and what they say (sections 6.2 and 6.4 of the protocol).

#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// Visible outside of a shared library.
#if defined(__GNUC__) && !defined(_WIN32)
#pragma GCC visibility push(default)
#endif

namespace ugi {

/// "done" as a turn of its own in the draft.
struct Done {
  bool operator==(const Done&) const = default;
};

/// A piece from the hand, as in `P*e3`, `T*e4^1` or `P*e3!`.
struct Drop {
  char piece = 'P';  ///< One of MGLJSNRYFPCAKT, always upper case.
  std::string to{};
  std::vector<int> betray{};  ///< The tiers that change sides: {}, {1}, {2} or {1, 2}.
  bool done = false;          ///< With `!`: the last placement of this player.

  bool operator==(const Drop&) const = default;
};

enum class Action { move, stack, capture };

/// A piece from one square to another, as in `e3e4`, `e3e4=`, `e3e4x` or `e3e4=^12`.
struct BoardMove {
  std::string from{};
  std::string to{};
  Action action = Action::move;
  std::vector<int> betray{};  ///< As in Drop, and only with Action::stack.

  bool operator==(const BoardMove&) const = default;
};

using Move = std::variant<Done, Drop, BoardMove>;

/// The occupied squares, each with its tower from bottom to top: {"e4", "nT"}.
/// Upper case is White, lower case is Black.
using Board = std::map<std::string, std::string>;

/// Empty if the text is no move.
std::optional<Move> parse_move(std::string_view text);

/// Throws std::invalid_argument if the move cannot be written.
std::string format_move(const Move& move);

/// Empty if the text is no board.
std::optional<Board> parse_board(std::string_view text);

/// Throws std::invalid_argument if the board cannot be written.
std::string format_board(const Board& board);

}  // namespace ugi

#if defined(__GNUC__) && !defined(_WIN32)
#pragma GCC visibility pop
#endif
