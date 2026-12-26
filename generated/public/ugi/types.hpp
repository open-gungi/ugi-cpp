// Made by quicktype from spec/ugi.types.schema.json with tools/generate.sh. Do not edit.
// The sections named here are those of spec/ugi.md.

#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

// Visible outside of a shared library.
#if defined(__GNUC__) && !defined(_WIN32)
#pragma GCC visibility push(default)
#endif

namespace ugi {

enum class ErrorKind : int {
  busy,
  cancelled,
  engine_failure,
  game_over,
  illegal_move,
  invalid_option,
  invalid_params,
  invalid_position,
  invalid_request,
  not_initialized,
  parse_error,
  unknown_method,
  unsupported_feature,
  unsupported_rules,
  unsupported_version
};

enum class Reason : int {
  insufficient_material,
  marshal_captured,
  mate,
  ply_limit,
  repetition,
  stalemate
};

enum class Color : int { black, white };

/**
 * Section 5.4. `winner` and `reason` are there if `over` is true; `winner` is null for a
 * draw.
 */
struct Status {
  bool over{};
  std::optional<Color> winner{};
  std::optional<Reason> reason{};
};

struct ErrorData {
  ErrorKind kind{};
  std::optional<std::string> field{};
  std::optional<std::string> setting{};
  std::optional<std::int64_t> index{};
  std::optional<std::string> move{};
  std::optional<std::string> in{};
  std::optional<Status> status{};
  std::optional<std::string> feature{};
  std::optional<std::string> option{};
};

/**
 * Section 9.
 */
struct Error {
  std::int64_t code{};
  std::string message{};
  ErrorData data{};
};

struct ClientInfo {
  std::string name{};
  std::optional<std::string> version{};
};

struct InitializeParams {
  std::vector<std::string> versions{};
  ClientInfo client{};
};

struct EngineInfo {
  std::string name{};
  std::optional<std::string> version{};
  std::optional<std::string> author{};
  std::optional<std::string> url{};
};

using Number = std::variant<double, std::int64_t>;

using OptionValue = std::variant<bool, double, std::int64_t, std::string>;

/**
 * Section 8.
 */
struct Option {
  std::string name{};
  std::optional<std::string> description{};
  /**
   * boolean, integer, number, string, choice
   */
  std::string type{};
  OptionValue default_value{};
  std::optional<Number> min{};
  std::optional<Number> max{};
  std::optional<std::vector<std::string>> choices{};
};

struct SupportedRules {
  std::string format{};
  std::string ruleset{};
};

struct InitializeResult {
  std::string version{};
  EngineInfo engine{};
  std::vector<SupportedRules> rules{};
  std::optional<bool> custom_rules{};
  /**
   * timeMs, nodes, depth, clock
   */
  std::vector<std::string> limits{};
  /**
   * ponder, lines, only, seed
   */
  std::vector<std::string> features{};
  std::vector<Option> options{};
};

struct Drafting {
  bool white{};
  bool black{};
};

struct Hands {
  std::map<std::string, std::int64_t> white{};
  std::map<std::string, std::int64_t> black{};
};

/**
 * Section 6.2.
 */
struct Start {
  std::string board{};
  Hands hands{};
  Color turn{};
  std::optional<Drafting> drafting{};
  std::optional<Color> first_player{};
  std::optional<std::int64_t> ply{};
};

/**
 * Section 6.
 */
struct Position {
  std::optional<Start> start{};
  /**
   * Moves of section 6.4. Text that is none is no error of the message: the engine answers
   * illegalMove.
   */
  std::vector<std::string> moves{};
};

enum class Format : int { advanced, beginner, intermediate, intro };

enum class Betrayal : int { all, any, any_if_all };

enum class DraftDone : int { own_turn, with_placement };

enum class DraftEnd : int { all_placed, both_done, second_player_done };

enum class FirstMove : int { first_done, first_player, last_done, second_player };

/**
 * Section 5.2. A missing setting has its value of ligungi-0.26.
 */
struct RulesetSettings {
  std::optional<DraftDone> draft_done{};
  std::optional<DraftEnd> draft_end{};
  std::optional<FirstMove> first_move{};
  std::optional<Betrayal> betrayal{};
  std::optional<bool> expose_marshal{};
  std::optional<std::int64_t> ply_limit{};
};

using Ruleset = std::variant<RulesetSettings, std::string>;

/**
 * Section 5.
 */
struct Rules {
  Format format{};
  Ruleset ruleset{};
};

struct LegalMovesParams {
  Rules rules{};
  Position position{};
};

struct LegalMovesResult {
  std::vector<std::string> moves{};
  std::optional<Color> turn{};
  Status status{};
};

struct PlayerClock {
  std::int64_t remaining_ms{};
  std::optional<std::int64_t> increment_ms{};
  std::optional<std::int64_t> byoyomi_ms{};
};

struct Clock {
  PlayerClock white{};
  PlayerClock black{};
};

using Id = std::variant<std::int64_t, std::string>;

struct PonderHitParams {
  Id search{};
  std::optional<Clock> clock{};
};

/**
 * Section 4.5.
 */
struct Limits {
  std::optional<std::int64_t> time_ms{};
  std::optional<std::int64_t> nodes{};
  std::optional<std::int64_t> depth{};
  std::optional<Clock> clock{};
  std::optional<bool> infinite{};
};

struct SearchParams {
  Rules rules{};
  Position position{};
  Limits limits{};
  std::optional<std::string> game{};
  std::optional<bool> progress{};
  std::optional<std::int64_t> lines{};
  std::optional<std::vector<std::string>> only{};
  std::optional<std::int64_t> seed{};
  std::optional<bool> ponder{};
};

/**
 * Section 7.
 */
struct Score {
  std::optional<std::vector<double>> wdl{};
  std::optional<std::int64_t> cp{};
  std::optional<std::int64_t> mate{};
};

struct Line {
  std::vector<std::string> moves{};
  std::optional<Score> score{};
};

struct Stats {
  std::optional<std::int64_t> nodes{};
  std::optional<std::int64_t> depth{};
  std::optional<std::int64_t> time_ms{};
};

struct SearchResult {
  std::string move{};
  std::optional<std::vector<Line>> lines{};
  std::optional<Stats> stats{};
};

struct SetOptionsParams {
  std::map<std::string, OptionValue> options{};
};

struct StopParams {
  Id search{};
  std::optional<bool> discard{};
};

struct StopResult {
  bool stopped{};
};

struct Progress {
  std::optional<std::vector<Line>> lines{};
  std::optional<Stats> stats{};
};

}  // namespace ugi

#if defined(__GNUC__) && !defined(_WIN32)
#pragma GCC visibility pop
#endif
