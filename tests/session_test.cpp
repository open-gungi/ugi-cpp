// What the shared tests leave to each library.

#include <doctest/doctest.h>

#include <chrono>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <thread>
#include <types_json.hpp>
#include <ugi/notation.hpp>
#include <utility>
#include <vector>

#include "fake_engine.hpp"
#include "support.hpp"

namespace {

using nlohmann::json;
using std::chrono::milliseconds;

const ugi::Rules kRules{.format = ugi::Format::advanced, .ruleset = "ligungi-0.26"};
const ugi::SearchParams kSearch{.rules = kRules, .position = {}, .limits = {.time_ms = 1000}};

const json kGoodEngine{{"version", "0.1"},
                       {"engine", {{"name", "Scripted"}}},
                       {"rules", {{{"format", "advanced"}, {"ruleset", "ligungi-0.26"}}}},
                       {"limits", {"timeMs"}},
                       {"features", json::array()},
                       {"options", json::array()}};

// A session with an engine that this test plays.
class Table {
 public:
  Table() : session_(open()) {}
  Table(const Table&) = delete;
  Table& operator=(const Table&) = delete;
  ~Table() { engine_.end_output(); }

  ugi::Session& session() { return session_; }
  FakeEngine& engine() { return engine_; }

  json read() {
    const auto line = engine_.read();
    REQUIRE(line.has_value());
    return json::parse(*line);
  }
  void write(json message) {
    message["jsonrpc"] = "2.0";
    engine_.write(message.dump() + "\n");
  }
  void tell_progress(const json& id, int nodes) {
    write({{"method", "progress"}, {"params", {{"search", id}, {"stats", {{"nodes", nodes}}}}}});
  }
  // Shows that the session still works, and that everything written before has been read.
  void check_ping() {
    const auto ping = session_.ping();
    write({{"id", read()["id"]}, {"result", json::object()}});
    ping.wait();
  }

 private:
  ugi::Session open() {
    ugi::Opening opening = ugi::connect(engine_.stream(), {.name = "Tests", .version = "1"});
    const json request = read();
    CHECK(request["params"]["client"] == json{{"name", "Tests"}, {"version", "1"}});
    write({{"id", request["id"]}, {"result", kGoodEngine}});
    ugi::Session session = opening.wait();
    CHECK(opening.done());
    CHECK_THROWS_AS(opening.wait(), std::logic_error);
    return session;
  }

  const Limit limit_{std::chrono::seconds(30)};
  FakeEngine engine_;
  ugi::Session session_;
};

json outcome(const ugi::Search& search) {
  return outcome_of([&]() -> json { return search.wait(); });
}

}  // namespace

TEST_CASE("a search that goes away is stopped") {
  Table table;
  json search;
  json stop;
  {
    const ugi::Search given_up = table.session().search(kSearch);
    search = table.read();
  }
  stop = table.read();
  CHECK(stop["method"] == "stop");
  CHECK(stop["params"] == json{{"search", search["id"]}, {"discard", true}});

  // What still comes for it is dropped.
  table.tell_progress(search["id"], 1);
  table.write({{"id", search["id"]}, {"result", {{"move", "done"}}}});
  table.write({{"id", stop["id"]}, {"result", {{"stopped", false}}}});
  table.check_ping();
}

TEST_CASE("a search that another takes the place of is stopped") {
  Table table;
  ugi::Search search = table.session().search(kSearch);
  const json first = table.read();
  search = table.session().search(kSearch);
  CHECK(table.read()["method"] == "search");
  CHECK(table.read()["params"] == json{{"search", first["id"]}, {"discard", true}});
  const ugi::Search moved = std::move(search);
  CHECK(table.engine().read(milliseconds(50)) == std::nullopt);
}

TEST_CASE("a search that has ended is not stopped when it goes away") {
  Table table;
  {
    const ugi::Search search = table.session().search(kSearch);
    table.write({{"id", table.read()["id"]}, {"result", {{"move", "done"}}}});
    CHECK(search.wait().move == "done");
    CHECK(search.wait().move == "done");
    CHECK(search.wait_for(milliseconds(0)).move == "done");
  }
  CHECK(table.engine().read(milliseconds(50)) == std::nullopt);
}

TEST_CASE("progress that nobody takes") {
  Table table;
  const ugi::Search search = table.session().search(kSearch);
  const json id = table.read()["id"];
  const auto tell = [&](int first, int last) {
    for (int nodes = first; nodes <= last; ++nodes) {
      table.tell_progress(id, nodes);
    }
    table.check_ping();
  };
  // Takes what waits: these numbers, and no others.
  const auto check_waiting = [&](std::int64_t first, std::int64_t last) {
    for (std::int64_t nodes = first; nodes <= last; ++nodes) {
      const auto progress = search.next_progress(milliseconds(0));
      REQUIRE(progress.has_value());
      CHECK(progress->stats->nodes == nodes);
    }
    CHECK_FALSE(search.next_progress(milliseconds(1)).has_value());
  };

  tell(1, 64);
  check_waiting(1, 64);
  tell(1, 65);
  check_waiting(2, 65);
  tell(1, 5000);
  check_waiting(4937, 5000);
  CHECK_FALSE(search.done());
}

TEST_CASE("progress that nobody takes is limited in bytes, too") {
  Table table;
  const ugi::Search search = table.session().search(kSearch);
  const json id = table.read()["id"];
  const auto tell = [&](std::int64_t last, std::size_t bytes) {
    for (std::int64_t nodes = 1; nodes <= last; ++nodes) {
      json message{{"jsonrpc", "2.0"},
                   {"method", "progress"},
                   {"params", {{"search", id}, {"stats", {{"nodes", nodes}}}, {"x-pad", ""}}}};
      message["params"]["x-pad"] = std::string(bytes - message.dump().size(), 'a');
      table.write(message);
    }
    table.check_ping();
  };
  const auto check_waiting = [&](std::int64_t first, std::int64_t last) {
    for (std::int64_t nodes = first; nodes <= last; ++nodes) {
      const auto progress = search.next_progress(milliseconds(0));
      REQUIRE(progress.has_value());
      CHECK(progress->stats->nodes == nodes);
    }
    CHECK_FALSE(search.next_progress(milliseconds(0)).has_value());
  };

  constexpr std::size_t kMebibyte = std::size_t{1024} * 1024;
  tell(16, kMebibyte);
  check_waiting(1, 16);
  tell(17, kMebibyte);
  check_waiting(2, 17);
  tell(40, kMebibyte / 2);
  check_waiting(9, 40);
}

TEST_CASE("a board of which only the engine can say that it is none") {
  Table table;
  const auto sends = [&](const std::string& board) {
    CAPTURE(board);
    ugi::SearchParams params = kSearch;
    params.position.start = ugi::Start{.board = board};
    CHECK_FALSE(ugi::parse_board(board).has_value());
    try {
      const auto search = table.session().search(params);
      CHECK(table.read()["params"]["position"]["start"]["board"] == board);
    } catch (const std::invalid_argument&) {
      return false;
    }
    CHECK(table.read()["method"] == "stop");
    return true;
  };
  CHECK(sends("8/9/9/9/9/9/9/9/9"));
  CHECK(sends("9/9/9/9/9/9/9/9/9(PPP)9"));
  CHECK_FALSE(sends("9/9/9/9/9/9/9/9"));
  CHECK_FALSE(sends("9/9/9/9/9/9/9/9/9/9"));
  CHECK_FALSE(sends("45/9/9/9/9/9/9/9/9"));
  CHECK_FALSE(sends("(P)/9/9/9/9/9/9/9/9"));
  CHECK_FALSE(sends("(P)8/9/9/9/9/9/9/9/9"));
  CHECK_FALSE(sends("/9/9/9/9/9/9/9/9"));
}

TEST_CASE("params that the protocol does not allow are refused before anything is sent") {
  Table table;
  const auto refuses = [&](const ugi::SearchParams& params, const std::string& place) {
    CAPTURE(place);
    try {
      const auto search = table.session().search(params);
      FAIL("it was sent");
    } catch (const std::invalid_argument& error) {
      CHECK_MESSAGE(std::string(error.what()).starts_with("ugi: " + place),
                    std::string(error.what()));
    }
  };
  const auto with = [](auto change) {
    ugi::SearchParams params = kSearch;
    change(params);
    return params;
  };
  const auto with_start = [&](auto change) {
    ugi::Start start{.board = "4m4/9/9/9/9/9/9/9/4M4"};
    change(start);
    return with([&](auto& params) { params.position.start = start; });
  };
  const std::int64_t too_large = std::int64_t{1} << 53;

  refuses(with([](auto& p) { p.limits = {}; }), "limits is empty");
  refuses(with([](auto& p) { p.limits.time_ms = 0; }), "limits.timeMs");
  refuses(with([](auto& p) { p.limits.nodes = -1; }), "limits.nodes");
  refuses(with([](auto& p) { p.limits.depth = 0; }), "limits.depth");
  refuses(with([&](auto& p) { p.limits.nodes = too_large; }), "limits.nodes");
  refuses(with([](auto& p) { p.limits.infinite = true; }), "limits has more");
  refuses(with([](auto& p) { p.limits = {.infinite = false}; }), "limits.infinite");
  refuses(with([](auto& p) { p.limits.clock = ugi::Clock{.white = {.remaining_ms = -1}}; }),
          "limits.clock.white.remainingMs");
  refuses(with([](auto& p) { p.lines = 0; }), "lines");
  refuses(with([](auto& p) { p.only = std::vector<std::string>(); }), "only");
  refuses(with([&](auto& p) { p.seed = -too_large; }), "seed");
  refuses(with([](auto& p) { p.rules.ruleset = ""; }), "rules.ruleset");
  refuses(with([](auto& p) { p.rules.ruleset = ugi::RulesetSettings{.ply_limit = 0}; }),
          "rules.ruleset.plyLimit");
  refuses(with([](auto& p) { p.game = "\xff"; }), "a text");
  refuses(with_start([](auto& s) { s.board = "9"; }), "position.start.board");
  refuses(with_start([](auto& s) { s.hands.white = {{"p", 1}}; }), "position.start.hands.white.p");
  refuses(with_start([](auto& s) { s.hands.black = {{"P", 0}}; }), "position.start.hands.black.P");
  refuses(with_start([](auto& s) { s.ply = -1; }), "position.start.ply");

  const double no_number = std::numeric_limits<double>::quiet_NaN();
  CHECK_THROWS_AS((void)table.session().set_options({{"a", no_number}}), std::invalid_argument);
  CHECK_THROWS_AS((void)table.session().set_options({{"a", too_large}}), std::invalid_argument);

  CHECK(table.engine().read(milliseconds(50)) == std::nullopt);
  table.check_ping();
}

TEST_CASE("values that nobody asked for may be as deep as a message is long") {
  constexpr std::size_t kDepth = 500'000;
  const std::string deep = std::string(kDepth, '[') + std::string(kDepth, ']');
  Table table;
  table.engine().write(R"({"jsonrpc":"2.0","method":"x-deep","params":)" + deep + "}\n");
  table.check_ping();

  auto ping = table.session().ping();
  table.engine().write(R"({"jsonrpc":"2.0","x-deep":)" + deep + R"(,"id":)" +
                       table.read()["id"].dump() + R"(,"result":{}})" + "\n");
  ping.wait();

  ping = table.session().ping();
  table.engine().write(R"({"jsonrpc":"2.0","id":)" + table.read()["id"].dump() +
                       R"(,"error":{"code":6,"message":"","data":{"kind":"gameOver","status":)" +
                       R"({"over":true,"winner":null,"reason":"mate","x-deep":)" + deep + "}}}}\n");
  CHECK_THROWS_AS(ping.wait(), ugi::EngineError);

  const auto search = table.session().search(kSearch);
  table.engine().write(R"({"jsonrpc":"2.0","id":)" + table.read()["id"].dump() +
                       R"(,"result":{"move":"done","x-deep":)" + deep + "}}\n");
  CHECK(search.wait().move == "done");

  ping = table.session().ping();
  table.engine().write(R"({"jsonrpc":)" + deep + "}\n");
  CHECK(outcome_of([&] { return answer(ping); }) == json{{"fails", "broken"}});
}

TEST_CASE("fields that mean nothing where they are") {
  Table table;
  const auto ping = table.session().ping();
  table.write(
      {{"id", table.read()["id"]},
       {"method", 7},
       {"error",
        {{"code", 7},
         {"message", "no"},
         {"data", {{"kind", "busy"}, {"index", "x"}, {"status", 500}, {"move", nullptr}}}}}});
  try {
    ping.wait();
    FAIL("no error came");
  } catch (const ugi::EngineError& error) {
    CHECK(error.kind() == ugi::ErrorKind::busy);
    CHECK_FALSE(error.error().data.index.has_value());
    CHECK(std::string(error.what()) == "busy: no");
  }

  const auto moves = table.session().legal_moves(kRules, {});
  table.write({{"id", table.read()["id"]},
               {"result",
                {{"moves", {"done"}},
                 {"turn", "black"},
                 {"status", {{"over", false}, {"winner", 7}, {"reason", nullptr}}}}}});
  CHECK(moves.wait().turn == ugi::Color::black);
  CHECK_FALSE(moves.wait().status.winner.has_value());
}

TEST_CASE("results that the shared vectors do not have") {
  const auto fails = [](const char* method, const json& result) {
    CAPTURE(result.dump());
    Table table;
    if (std::string(method) == "legalMoves") {
      const auto call = table.session().legal_moves(kRules, {});
      table.write({{"id", table.read()["id"]}, {"result", result}});
      CHECK(outcome_of([&] { return answer(call); }) == json{{"fails", "broken"}});
    } else {
      const auto search = table.session().search(kSearch);
      table.write({{"id", table.read()["id"]}, {"result", result}});
      CHECK(outcome(search) == json{{"fails", "broken"}});
    }
  };
  fails("legalMoves",
        {{"moves", {"done", "done"}}, {"turn", "white"}, {"status", {{"over", false}}}});
  const json draw{{"over", true}, {"winner", nullptr}, {"reason", "repetition"}};
  fails("legalMoves", {{"moves", {"done"}}, {"status", draw}});
  fails("legalMoves", {{"moves", json::array()}, {"turn", nullptr}, {"status", draw}});
  fails("search", {{"move", "done"}, {"stats", {{"nodes", 4.0}}}});
  fails("search",
        {{"move", "done"}, {"lines", {{{"moves", {"done"}}, {"score", {{"cp", UINT64_MAX}}}}}}});
  fails("search", {{"move", "done"}, {"lines", nullptr}});
}

TEST_CASE("progress of a call that is no search") {
  Table table;
  const auto ping = table.session().ping();
  table.tell_progress(table.read()["id"], 1);
  CHECK(outcome_of([&] { return answer(ping); }) == json{{"fails", "broken"}});
}

TEST_CASE("an engine that breaks the protocol is quoted") {
  Table table;
  const auto ping = table.session().ping();
  table.engine().write("thinking \x01\xff" + std::string(1000, '.') + "\n");
  try {
    ping.wait();
    FAIL("it was understood");
  } catch (const ugi::SessionError& error) {
    const std::string message = error.what();
    CAPTURE(message);
    CHECK(message.find("no JSON") != std::string::npos);
    CHECK(message.find("thinking \\u0001") != std::string::npos);
    CHECK(message.size() < 300);
  }
}

TEST_CASE("time limits") {
  Table table;
  const auto ping = table.session().ping();
  const json id = table.read()["id"];
  std::thread engine([&] {
    std::this_thread::sleep_for(milliseconds(20));
    table.write({{"id", id}, {"result", json::object()}});
  });
  ping.wait_for(milliseconds::max());
  engine.join();

  const auto late = table.session().ping();
  const json late_id = table.read()["id"];
  CHECK_THROWS_AS(late.wait_for(milliseconds(0)), ugi::SessionError);
  table.write({{"id", late_id}, {"result", json::object()}});
  table.check_ping();
  CHECK(outcome_of([&] { return answer(late); }) == json{{"fails", "timeout"}});
}

TEST_CASE("closing again after a time limit") {
  Table table;
  const auto close = table.session().close();
  CHECK_THROWS_AS(close.wait_for(milliseconds(0)), ugi::SessionError);
  const auto again = table.session().close();
  CHECK_FALSE(again.done());
  table.engine().end_output();
  CHECK(again.wait() == std::nullopt);
  CHECK_THROWS_AS(close.wait(), ugi::SessionError);
  CHECK(table.session().close().wait() == std::nullopt);
}

TEST_CASE("a program that looks again and again and never waits") {
  Table table;
  const ugi::Search search = table.session().search(kSearch);
  const json id = table.read()["id"];
  std::thread engine([&] {
    for (int nodes = 1; nodes <= 50; ++nodes) {
      table.tell_progress(id, nodes);
    }
    table.write({{"id", id}, {"result", {{"move", "done"}}}});
  });
  while (!search.done()) {
    std::this_thread::yield();
  }
  std::int64_t taken = 0;
  while (const auto progress = search.next_progress(milliseconds(0))) {
    CHECK(progress->stats->nodes == ++taken);
  }
  CHECK(taken == 50);
  CHECK(search.wait_for(milliseconds(0)).move == "done");
  engine.join();
}

TEST_CASE("threads that wait when the session goes away") {
  FakeEngine engine;
  std::vector<std::thread> threads;
  std::vector<json> outcomes(4);
  {
    ugi::Opening opening = ugi::connect(engine.stream());
    const json id = json::parse(engine.read().value())["id"];
    engine.write(json{{"jsonrpc", "2.0"}, {"id", id}, {"result", kGoodEngine}}.dump() + "\n");
    ugi::Session first = opening.wait();
    const ugi::Session session = std::move(first);
    const auto search = std::make_shared<ugi::Search>(session.search(kSearch));
    for (json& outcome_here : outcomes) {
      threads.emplace_back([&outcome_here, search] { outcome_here = outcome(*search); });
    }
    engine.end_output();
    CHECK(session.close().wait() == std::nullopt);
    CHECK(session.close().wait() == std::nullopt);
  }
  for (auto& thread : threads) {
    thread.join();
  }
  for (const json& outcome_here : outcomes) {
    // Whichever is noticed first.
    CHECK((outcome_here == json{{"fails", "closed"}} || outcome_here == json{{"fails", "ended"}}));
  }
}

TEST_CASE("an opening that nobody waits for") {
  FakeEngine engine;
  {
    const ugi::Opening opening = ugi::connect(engine.stream());
    engine.end_output();
  }
  CHECK(engine.input_closed());
  CHECK(json::parse(engine.read().value())["method"] == "initialize");
  CHECK_FALSE(engine.read(milliseconds(0)).has_value());
}

TEST_CASE("quit goes out behind what still waits to be sent") {
  Table table;
  table.engine().take_input(false);
  const auto ping = table.session().ping();
  const ugi::Search search = table.session().search(kSearch);
  const auto close = table.session().close();
  table.engine().take_input(true);
  CHECK(table.read()["method"] == "ping");
  CHECK(table.read()["method"] == "search");
  CHECK(table.read()["method"] == "quit");
  CHECK(table.engine().input_closed());
}

TEST_CASE("an engine whose end cannot be seen gets the whole two seconds") {
  Table table;
  const auto begin = std::chrono::steady_clock::now();
  CHECK(table.session().close().wait() == std::nullopt);
  const auto taken = std::chrono::steady_clock::now() - begin;
  CHECK(taken >= std::chrono::seconds(2));
  CHECK(taken < std::chrono::seconds(5));
}

TEST_CASE("the numbers of an option") {
  // Gives `max` as the program sees it; empty if the engine counts as broken.
  const auto max_of = [](const std::string& type, const std::string& max) {
    FakeEngine engine;
    ugi::Opening opening = ugi::connect(engine.stream());
    json result = kGoodEngine;
    result["options"] = {
        {{"name", "a"}, {"type", type}, {"default", 0}, {"max", json::parse(max)}}};
    const json id = json::parse(engine.read().value())["id"];
    engine.write(json{{"jsonrpc", "2.0"}, {"id", id}, {"result", result}}.dump() + "\n");
    std::optional<ugi::Number> given;
    try {
      given = opening.wait().info().options.at(0).max;
    } catch (const ugi::SessionError& error) {
      CHECK(error.why() == ugi::Failure::broken);
    }
    engine.end_output();
    return given;
  };
  CHECK(max_of("integer", "9007199254740991") == ugi::Number(std::int64_t{9007199254740991}));
  CHECK(max_of("integer", "9007199254740992") == std::nullopt);
  CHECK(max_of("integer", "-9007199254740992") == std::nullopt);
  CHECK(max_of("integer", "18446744073709551615") == std::nullopt);
  CHECK(max_of("integer", "3.0") == std::nullopt);
  CHECK(max_of("number", "3.5") == ugi::Number(3.5));
  CHECK(max_of("number", "1000000000000000000") == ugi::Number(1e18));
  CHECK(max_of("later", "18446744073709551615") == ugi::Number(18446744073709551615.0));
}

TEST_CASE("a stream that throws has ended") {
  class Throwing : public ugi::Stream {
   public:
    std::size_t read(std::span<char> /*buffer*/) override { throw std::runtime_error("no"); }
    bool write(std::string_view /*bytes*/) override { throw std::runtime_error("no"); }
    void close_input() override {}
    void cancel() override {}
  };
  ugi::Opening opening = ugi::connect(std::make_unique<Throwing>());
  CHECK(outcome_of([&]() -> json { return opening.wait().info(); }) == json{{"fails", "ended"}});
}
