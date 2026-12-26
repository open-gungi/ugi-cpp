// spec/client/vectors.json, and what spec/conformance/cases.json has for a client.

#include <doctest/doctest.h>

#include <array>
#include <chrono>
#include <set>
#include <string>
#include <types_json.hpp>
#include <ugi/notation.hpp>

#include "fake_engine.hpp"
#include "support.hpp"

namespace {

using nlohmann::json;

const json& vectors() {
  static const json file = read_json("client/vectors.json");
  return file;
}

const json kGoodEngine{{"version", "0.1"},
                       {"engine", {{"name", "Scripted"}}},
                       {"rules", {{{"format", "advanced"}, {"ruleset", "ligungi-0.26"}}}},
                       {"limits", {"timeMs"}},
                       {"features", json::array()},
                       {"options", json::array()}};

const ugi::Rules kRules{.format = ugi::Format::advanced, .ruleset = "ligungi-0.26"};

json next_id(FakeEngine& engine) {
  const auto line = engine.read();
  REQUIRE(line.has_value());
  return json::parse(*line)["id"];
}

void respond(FakeEngine& engine, const char* field, const json& value) {
  engine.write(json{{"jsonrpc", "2.0"}, {"id", next_id(engine)}, {field, value}}.dump() + "\n");
}

// Has an engine answer the fitting call with this value, and tells how that call ended.
json play(const std::string& type, const json& value) {
  const Limit limit(std::chrono::seconds(30));
  FakeEngine engine;
  ugi::Opening opening = ugi::connect(engine.stream());
  const bool is_initialize = type == "InitializeResult";
  respond(engine, "result", is_initialize ? value : kGoodEngine);
  std::optional<ugi::Session> session;
  json outcome = outcome_of([&]() -> json {
    session = opening.wait();
    return session->info();
  });

  if (type == "Error") {
    const auto call = session->ping();
    respond(engine, "error", value);
    outcome = outcome_of([&] { return answer(call); });
  } else if (type == "PingResult") {
    const auto call = session->ping();
    respond(engine, "result", value);
    outcome = outcome_of([&] { return answer(call); });
  } else if (type == "LegalMovesResult") {
    const auto call = session->legal_moves(kRules, {});
    respond(engine, "result", value);
    outcome = outcome_of([&] { return answer(call); });
  } else if (type == "SearchResult") {
    const auto search = session->search({.rules = kRules, .limits = {.time_ms = 1}});
    respond(engine, "result", value);
    outcome = outcome_of([&]() -> json { return search.wait(); });
  } else if (type == "StopResult") {
    const auto search = session->search({.rules = kRules, .limits = {.time_ms = 1}});
    next_id(engine);
    const auto call = search.stop();
    respond(engine, "result", value);
    outcome = outcome_of([&] { return answer(call); });
  } else if (type == "Progress") {
    const auto search = session->search({.rules = kRules, .limits = {.time_ms = 1}});
    json params = value;
    params["search"] = next_id(engine);
    engine.write(json{{"jsonrpc", "2.0"}, {"method", "progress"}, {"params", params}}.dump() +
                 "\n");
    const auto progress = search.next_progress();
    outcome = progress ? json{{"result", *progress}}
                       : outcome_of([&]() -> json { return search.wait(); });
  } else {
    REQUIRE(is_initialize);
  }
  engine.end_output();
  return outcome;
}

template <class T>
json there_and_back(const json& value) {
  return value.get<T>();
}

json to_json_value(const ugi::Move& move) {
  if (const auto* drop = std::get_if<ugi::Drop>(&move)) {
    return {{"kind", "drop"},
            {"piece", std::string{drop->piece}},
            {"to", drop->to},
            {"betray", drop->betray},
            {"done", drop->done}};
  }
  if (const auto* board_move = std::get_if<ugi::BoardMove>(&move)) {
    constexpr std::array<const char*, 3> kActions{"move", "stack", "capture"};
    return {{"kind", "board"},
            {"from", board_move->from},
            {"to", board_move->to},
            {"action", kActions.at(static_cast<std::size_t>(board_move->action))},
            {"betray", board_move->betray}};
  }
  return {{"kind", "done"}};
}

void find_moves(const json& value, std::set<std::string>& found) {
  for (const auto& [field, inner] : value.items()) {
    if (field == "moves") {
      found.insert(inner.begin(), inner.end());
    } else if (inner.is_structured()) {
      find_moves(inner, found);
    }
  }
}

}  // namespace

TEST_CASE("results, errors and progress") {
  for (const json& vector : vectors()["results"]) {
    CAPTURE(vector.dump());
    const json outcome = play(vector["type"], vector["value"]);
    if (vector["ok"] == true) {
      const char* field = vector["type"] == "Error" ? "error" : "result";
      REQUIRE_MESSAGE(outcome.contains(field), outcome.dump());
      CHECK(difference(vector["value"], outcome[field]) == "");
    } else {
      CHECK(outcome == json{{"fails", "broken"}});
    }
  }
}

TEST_CASE("params are written as they were read") {
  for (const json& vector : vectors()["params"]) {
    const std::string type = vector["type"];
    const json& value = vector["value"];
    json written;
    if (type == "SearchParams") {
      written = there_and_back<ugi::SearchParams>(value);
    } else if (type == "LegalMovesParams") {
      written = there_and_back<ugi::LegalMovesParams>(value);
    } else if (type == "SetOptionsParams") {
      written = there_and_back<ugi::SetOptionsParams>(value);
    } else if (type == "PonderHitParams") {
      written = there_and_back<ugi::PonderHitParams>(value);
    } else if (type == "StopParams") {
      written = there_and_back<ugi::StopParams>(value);
    } else {
      FAIL("a type that this test does not know: ", type);
    }
    CHECK(written.dump() == value.dump());
  }
}

TEST_CASE("moves") {
  for (const json& vector : vectors()["moves"]) {
    const std::string text = vector["text"];
    CAPTURE(text);
    const auto move = ugi::parse_move(text);
    CHECK((move ? to_json_value(*move) : json()) == vector["move"]);
    if (move) {
      CHECK(ugi::format_move(*move) == text);
    }
  }
}

TEST_CASE("boards") {
  for (const json& vector : vectors()["boards"]) {
    const std::string text = vector["text"];
    CAPTURE(text);
    const auto board = ugi::parse_board(text);
    CHECK((board ? json(*board) : json()) == vector["squares"]);
    if (board) {
      CHECK(ugi::format_board(*board) == text);
    }
  }
}

TEST_CASE("the moves and results of the conformance cases") {
  const json file = read_json("conformance/cases.json");
  std::set<std::string> moves;
  find_moves(file["cases"], moves);
  CHECK(moves.size() > 1000);
  for (const std::string& text : moves) {
    CAPTURE(text);
    const auto move = ugi::parse_move(text);
    REQUIRE(move.has_value());
    CHECK(ugi::format_move(*move) == text);
  }
  for (const json& example : file["cases"]) {
    CAPTURE(example["id"].get<std::string>());
    const json outcome = play("LegalMovesResult", example["result"]);
    REQUIRE_MESSAGE(outcome.contains("result"), outcome.dump());
    CHECK(difference(example["result"], outcome["result"]) == "");
  }
}

TEST_CASE("what cannot be written is refused") {
  for (const ugi::Move& move : std::initializer_list<ugi::Move>{
           ugi::Drop{.piece = 'Q', .to = "e3"},
           ugi::Drop{.piece = 'p', .to = "e3"},
           ugi::Drop{.piece = 'P', .to = "e10"},
           ugi::Drop{.piece = 'T', .to = "e3", .betray = {2, 1}},
           ugi::BoardMove{.from = "e3", .to = ""},
           ugi::BoardMove{.from = "e3", .to = "e4", .betray = {1}},
           ugi::BoardMove{.from = "e3", .to = "e4", .action = ugi::Action::capture, .betray = {1}},
       }) {
    CHECK_THROWS_AS(ugi::format_move(move), std::invalid_argument);
  }
  for (const ugi::Board& board : std::initializer_list<ugi::Board>{
           {{"j1", "P"}}, {{"e1", ""}}, {{"e1", "PPPP"}}, {{"e1", "Q"}}, {{"", "P"}}}) {
    CHECK_THROWS_AS(ugi::format_board(board), std::invalid_argument);
  }
}
