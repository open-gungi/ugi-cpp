#include <array>
#include <stdexcept>
#include <ugi/notation.hpp>
#include <utility>

#include "board_text.hpp"

namespace ugi {
namespace {

constexpr std::string_view kPieces = "MGLJSNRYFPCAKT";
constexpr std::string_view kPiecesOfBoth = "MGLJSNRYFPCAKTmgljsnryfpcakt";
constexpr std::string_view kFiles = "abcdefghi";
constexpr std::string_view kDigits = "123456789";

// Takes text from left to right.
class Scanner {
 public:
  explicit Scanner(std::string_view text) : rest_(text) {}

  bool at_end() const { return rest_.empty(); }
  bool sees(char character) const { return rest_.starts_with(character); }

  bool take(std::string_view text) {
    if (!rest_.starts_with(text)) {
      return false;
    }
    rest_.remove_prefix(text.size());
    return true;
  }

  // One of these characters, or 0.
  char take_one_of(std::string_view characters) {
    if (rest_.empty() || characters.find(rest_.front()) == std::string_view::npos) {
      return 0;
    }
    const char taken = rest_.front();
    rest_.remove_prefix(1);
    return taken;
  }

  // Empty if there is no square.
  std::string take_square() {
    const char file = take_one_of(kFiles);
    const char rank = file != 0 ? take_one_of(kDigits) : '\0';
    return rank != 0 ? std::string{file, rank} : std::string();
  }

  // What stands behind `^`; empty if that is nothing.
  std::vector<int> take_tiers() {
    if (take("12")) {
      return {1, 2};
    }
    const char tier = take_one_of("12");
    return tier != 0 ? std::vector<int>{tier - '0'} : std::vector<int>();
  }

 private:
  std::string_view rest_;
};

std::optional<Move> scan_drop(Scanner& text) {
  Drop drop{.piece = text.take_one_of(kPieces)};
  if (drop.piece == 0 || !text.take("*")) {
    return std::nullopt;
  }
  drop.to = text.take_square();
  if (text.take("^")) {
    drop.betray = text.take_tiers();
    if (drop.betray.empty()) {
      return std::nullopt;
    }
  }
  drop.done = text.take("!");
  return drop.to.empty() ? std::nullopt : std::optional<Move>(drop);
}

std::optional<Move> scan_board_move(Scanner& text) {
  BoardMove move{.from = text.take_square(), .to = text.take_square()};
  if (text.take("x")) {
    move.action = Action::capture;
  } else if (text.take("=")) {
    move.action = Action::stack;
    if (text.take("^")) {
      move.betray = text.take_tiers();
      if (move.betray.empty()) {
        return std::nullopt;
      }
    }
  }
  return move.from.empty() || move.to.empty() ? std::nullopt : std::optional<Move>(move);
}

std::string write_betrayal(const std::vector<int>& tiers) {
  std::string text;
  for (const int tier : tiers) {
    text += (text.empty() ? "^" : "") + std::to_string(tier);
  }
  return text;
}

std::string write(const Done& /*done*/) {
  return "done";
}

std::string write(const Drop& drop) {
  return std::string{drop.piece, '*'} + drop.to + write_betrayal(drop.betray) +
         (drop.done ? "!" : "");
}

std::string write(const BoardMove& move) {
  constexpr std::array<std::string_view, 3> kSigns{"", "=", "x"};
  return move.from + move.to + std::string(kSigns[static_cast<std::size_t>(move.action)]) +
         write_betrayal(move.betray);
}

// One piece, or two or three in parentheses; empty if there is neither.
std::string scan_tower(Scanner& text) {
  if (!text.take("(")) {
    const char piece = text.take_one_of(kPiecesOfBoth);
    return piece != 0 ? std::string{piece} : std::string();
  }
  std::string tower;
  while (const char piece = text.take_one_of(kPiecesOfBoth)) {
    tower += piece;
  }
  const bool closed = text.take(")");
  return closed && (tower.size() == 2 || tower.size() == 3) ? tower : std::string();
}

// Tells how many squares there are, and puts the occupied ones on the board. Empty if the text is
// no rank.
std::optional<std::size_t> scan_rank(Scanner& text, char rank, Board& board) {
  std::size_t squares = 0;
  bool after_digit = false;
  while (!text.at_end() && !text.sees('/')) {
    if (const char digit = after_digit ? '\0' : text.take_one_of(kDigits)) {
      squares += static_cast<std::size_t>(digit - '0');
      after_digit = true;
      continue;
    }
    std::string tower = scan_tower(text);
    if (tower.empty()) {
      return std::nullopt;
    }
    if (squares < kFiles.size()) {
      board.emplace(std::string{kFiles[squares], rank}, std::move(tower));
    }
    ++squares;
    after_digit = false;
  }
  return squares > 0 ? std::optional(squares) : std::nullopt;
}

struct BoardText {
  Board board;
  bool complete = true;  // Every rank has nine squares.
};

// Empty if the text is not written as a board is.
std::optional<BoardText> scan_board(std::string_view text) {
  Scanner scanner(text);
  BoardText scanned;
  for (char rank = '9'; rank >= '1'; --rank) {
    if (rank < '9' && !scanner.take("/")) {
      return std::nullopt;
    }
    const auto squares = scan_rank(scanner, rank, scanned.board);
    if (!squares) {
      return std::nullopt;
    }
    scanned.complete = scanned.complete && *squares == kFiles.size();
  }
  return scanner.at_end() ? std::optional(std::move(scanned)) : std::nullopt;
}

}  // namespace

bool detail::is_board_text(std::string_view text) {
  return scan_board(text).has_value();
}

std::optional<Move> parse_move(std::string_view text) {
  Scanner scanner(text);
  std::optional<Move> move;
  if (scanner.take("done")) {
    move = Done{};
  } else if (text.substr(0, 2).ends_with('*')) {
    move = scan_drop(scanner);
  } else {
    move = scan_board_move(scanner);
  }
  return scanner.at_end() ? move : std::nullopt;
}

std::string format_move(const Move& move) {
  std::string text = std::visit([](const auto& kind) { return write(kind); }, move);
  if (parse_move(text) != move) {
    throw std::invalid_argument("ugi: this is no move: " + text);
  }
  return text;
}

std::optional<Board> parse_board(std::string_view text) {
  auto scanned = scan_board(text);
  return scanned && scanned->complete ? std::optional(std::move(scanned->board)) : std::nullopt;
}

std::string format_board(const Board& board) {
  std::string text;
  for (char rank = '9'; rank >= '1'; --rank) {
    int empty = 0;
    const auto write_empty = [&] {
      text += empty > 0 ? std::to_string(std::exchange(empty, 0)) : "";
    };
    for (const char file : kFiles) {
      const auto tower = board.find(std::string{file, rank});
      if (tower == board.end()) {
        ++empty;
        continue;
      }
      write_empty();
      text += tower->second.size() == 1 ? tower->second : "(" + tower->second + ")";
    }
    write_empty();
    text += rank > '1' ? "/" : "";
  }
  if (parse_board(text) != board) {
    throw std::invalid_argument("ugi: this board cannot be written: " + text);
  }
  return text;
}

}  // namespace ugi
