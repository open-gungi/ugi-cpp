// spec/client/scenarios.json, played as section 3.1 of spec/client/client.md says.

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <regex>
#include <stdexcept>
#include <string>
#include <thread>
#include <types_json.hpp>
#include <vector>

#include "fake_engine.hpp"
#include "support.hpp"

namespace {

using nlohmann::json;
using std::chrono::milliseconds;
using std::chrono::seconds;

constexpr milliseconds kLook{50};

// {"$repeat": ["a", 1000]} stands for a text.
json expand(json value) {
  if (value.is_object() && value.contains("$repeat")) {
    std::string text;
    for (int i = 0; i < value["$repeat"][1].get<int>(); ++i) {
      text += value["$repeat"][0].get_ref<const std::string&>();
    }
    return text;
  }
  if (value.is_structured()) {
    for (json& inner : value) {
      inner = expand(std::move(inner));
    }
  }
  return value;
}

json as_other_type(const json& id) {
  if (id.is_number()) {
    return id.dump();
  }
  const std::string text = id;
  const bool is_number = !text.empty() && text.find_first_not_of("0123456789") == std::string::npos;
  return is_number ? json(std::stoll(text)) : json(text + " ");
}

// `"$number -0"` stands for a number that is written so.
std::string with_numbers(const std::string& text) {
  static const std::regex number("\"\\$number ([^\"]*)\"");
  return std::regex_replace(text, number, "$1");
}

bool matches(const json& expected, const json& actual) {
  if (expected == "*") {
    return true;
  }
  if (!expected.is_object() || !actual.is_object()) {
    return expected == actual;
  }
  for (const auto& [field, value] : expected.items()) {
    if (!actual.contains(field) || !matches(value, actual[field])) {
      return false;
    }
  }
  return expected.size() == actual.size();
}

// The progress that has been taken for one search, on a thread of its own from the start.
class Taken {
 public:
  explicit Taken(std::shared_ptr<ugi::Search> search)
      : thread_([this, search = std::move(search)] {
          while (const auto progress = search->next_progress()) {
            if (progress->stats && progress->stats->nodes) {
              const std::scoped_lock lock(mutex_);
              nodes_.push_back(*progress->stats->nodes);
            }
          }
          finished_ = true;
        }) {}
  Taken(const Taken&) = delete;
  Taken& operator=(const Taken&) = delete;
  ~Taken() { thread_.join(); }

  std::vector<std::int64_t> nodes() {
    const std::scoped_lock lock(mutex_);
    return nodes_;
  }

  // The search is over, and nothing is left to take.
  bool finished() const { return finished_; }

 private:
  std::mutex mutex_;
  std::vector<std::int64_t> nodes_;
  std::atomic<bool> finished_ = false;
  std::thread thread_;
};

class Play {
 public:
  explicit Play(const json& setups) : setups_(setups) {}
  Play(const Play&) = delete;
  Play& operator=(const Play&) = delete;

  ~Play() {
    engine_.end_output();
    if (session_) {
      session_->close();
    }
  }

  void step(const json& step) {
    CAPTURE(step.dump().substr(0, 400));
    if (step.contains("setup")) {
      for (const json& inner : setups_[step["setup"]]) {
        this->step(inner);
      }
    } else if (step.contains("call")) {
      call(step["call"], step["as"], expand(step.value("args", json::object())),
           step.contains("timeoutMs") ? std::optional(milliseconds(step["timeoutMs"]))
                                      : std::nullopt);
    } else if (step.contains("read")) {
      read(step["read"], step.value("as", ""));
    } else if (step.contains("write")) {
      const std::string end = step.value("end", "\n");
      write_in_pieces(with_numbers(with_ids(step["write"]).dump()) + end,
                      step.value("pieces", std::size_t{0}));
    } else if (step.contains("writeAll")) {
      std::string lines;
      for (const json& message : step["writeAll"]) {
        lines += with_ids(message).dump() + "\n";
      }
      engine_.write(lines);
    } else if (step.contains("writeText")) {
      engine_.write(expand(step["writeText"]).get_ref<const std::string&>());
    } else if (step.contains("writeHex")) {
      write_hex(step["writeHex"]);
    } else if (step.contains("writeLong")) {
      write_long(step["writeLong"]);
    } else if (step.contains("writeMany")) {
      write_many(step["writeMany"], step["of"]);
      patience_ = seconds(30);
    } else if (step.contains("result")) {
      const json outcome = outcome_of_call(step["result"]);
      REQUIRE_MESSAGE(outcome.contains("result"), outcome.dump());
      const json& given = outcome["result"];
      CHECK(difference(step["is"], only_expected(step["is"], given)) == "");
    } else if (step.contains("error")) {
      const json outcome = outcome_of_call(step["error"]);
      REQUIRE_MESSAGE(outcome.contains("error"), outcome.dump());
      check_error(step["is"], outcome["error"]);
    } else if (step.contains("fails")) {
      CHECK(outcome_of_call(step["fails"]) == json{{"fails", step["why"]}});
    } else if (step.contains("progress")) {
      check_progress(step);
    } else if (step.contains("open")) {
      CHECK(outcomes_.at(step["open"]).wait_for(kLook) == std::future_status::timeout);
    } else if (step.contains("silent")) {
      CHECK(engine_.read(kLook) == std::nullopt);
    } else if (step.contains("engineStopsReading")) {
      engine_.take_input(false);
    } else if (step.contains("engineReadsOn")) {
      engine_.take_input(true);
    } else if (step.contains("engineEnds")) {
      engine_.end_output();
    } else if (step.contains("inputClosed")) {
      CHECK(engine_.input_closed());
    } else {
      FAIL("a step that this test does not know");
    }
  }

 private:
  // Runs `wait` or, with a time limit, `wait_for` on a thread of its own.
  template <class Waited, class ToJson>
  void watch(const std::string& name, std::shared_ptr<Waited> waited,
             std::optional<milliseconds> limit, ToJson to_json) {
    outcomes_[name] = std::async(std::launch::async, [=] {
      return outcome_of([&]() -> json {
        if (limit) {
          return to_json([&] { return waited->wait_for(*limit); });
        }
        return to_json([&] { return waited->wait(); });
      });
    });
  }

  template <class T>
  void watch(const std::string& name, ugi::Call<T> call, std::optional<milliseconds> limit) {
    watch(name, std::make_shared<ugi::Call<T>>(std::move(call)), limit, [](auto wait) -> json {
      if constexpr (std::is_void_v<T> || std::is_same_v<T, ugi::ExitCode>) {
        wait();
        return json::object();
      } else {
        return wait();
      }
    });
  }

  // Params that do not fit are reported at once, by an exception of the call itself.
  void call(const std::string& method, const std::string& name, const json& args,
            std::optional<milliseconds> limit) {
    try {
      send(method, name, args, limit);
    } catch (const std::invalid_argument&) {
      std::promise<json> refused;
      refused.set_value({{"fails", "invalid"}});
      outcomes_[name] = refused.get_future();
    }
  }

  void send(const std::string& method, const std::string& name, const json& args,
            std::optional<milliseconds> limit) {
    if (method == "open") {
      auto opening = std::make_shared<ugi::Opening>(ugi::connect(engine_.stream()));
      watch(name, opening, limit, [this](auto wait) -> json {
        session_ = wait();
        return session_->info();
      });
    } else if (method == "ping") {
      watch(name, session_->ping(), limit);
    } else if (method == "setOptions") {
      watch(name, session_->set_options(args.get<ugi::SetOptionsParams>().options), limit);
    } else if (method == "legalMoves") {
      watch(name, session_->legal_moves(args["rules"], args["position"]), limit);
    } else if (method == "search") {
      auto search = std::make_shared<ugi::Search>(session_->search(args));
      searches_[name] = search;
      taken_[name] = std::make_unique<Taken>(search);
      watch(name, search, limit, [](auto wait) -> json { return wait(); });
    } else if (method == "stop") {
      watch(name, searches_.at(args["of"])->stop(args.value("discard", false)), limit);
    } else if (method == "ponderHit") {
      const auto clock =
          args.contains("clock") ? std::optional<ugi::Clock>(args["clock"]) : std::nullopt;
      watch(name, searches_.at(args["of"])->ponder_hit(clock), limit);
    } else {
      REQUIRE(method == "close");
      watch(name, session_->close(), limit);
    }
  }

  void read(const json& expected, const std::string& name) {
    const auto line = engine_.read();
    REQUIRE_MESSAGE(line.has_value(), "nothing has been sent");
    const json message = json::parse(*line);
    CAPTURE(line->substr(0, 400));
    CHECK(message["jsonrpc"] == "2.0");
    CHECK(message["method"] == expected["method"]);
    const json params = with_ids(expand(expected.value("params", json::object())));
    CHECK(matches(params, message.value("params", json::object())));
    REQUIRE(message.contains("id") == !name.empty());
    if (!name.empty()) {
      for (const auto& [other, id] : ids_) {
        CHECK(id != message["id"]);
      }
      ids_[name] = message["id"];
    }
  }

  json with_ids(json value) const {
    if (value.is_object() && value.contains("$number")) {
      return "$number " + value["$number"].get<std::string>();
    }
    if (value.is_structured()) {
      for (json& inner : value) {
        inner = with_ids(std::move(inner));
      }
    } else if (value.is_string()) {
      const std::string text = value;
      if (text.starts_with("$~")) {
        return as_other_type(ids_.at(text.substr(2)));
      }
      if (text.starts_with("$")) {
        return ids_.at(text.substr(1));
      }
    }
    return value;
  }

  void write_in_pieces(const std::string& bytes, std::size_t size) {
    for (std::size_t at = 0; at < bytes.size(); at += size > 0 ? size : bytes.size()) {
      engine_.write(std::string_view(bytes).substr(at, size > 0 ? size : bytes.size()));
      if (size > 0) {
        std::this_thread::yield();
      }
    }
  }

  void write_hex(const std::string& hex) {
    std::string bytes;
    for (std::size_t i = 0; i < hex.size(); i += 2) {
      bytes += static_cast<char>(std::stoi(hex.substr(i, 2), nullptr, 16));
    }
    engine_.write(bytes);
  }

  void write_long(std::size_t length) {
    json message = with_ids(json::parse(
        R"({"jsonrpc":"2.0","method":"progress","params":{"search":"$s","x-pad":""}})"));
    message["params"]["x-pad"] = std::string(length - message.dump().size(), 'a');
    REQUIRE(message.dump().size() == length);
    engine_.write(message.dump() + "\n");
  }

  void write_many(int number, const std::string& name) {
    std::string lines;
    for (int nodes = 1; nodes <= number; ++nodes) {
      lines += json{{"jsonrpc", "2.0"},
                    {"method", "progress"},
                    {"params", {{"search", ids_.at(name)}, {"stats", {{"nodes", nodes}}}}}}
                   .dump() +
               "\n";
    }
    engine_.write(lines);
  }

  json outcome_of_call(const std::string& name) {
    const auto& outcome = outcomes_.at(name);
    REQUIRE_MESSAGE(outcome.wait_for(patience_) == std::future_status::ready, name);
    return outcome.get();
  }

  // Every field that is named must be there; what else is there does not matter.
  static json only_expected(const json& expected, const json& given) {
    json kept = json::object();
    for (const auto& [field, value] : expected.items()) {
      if (given.contains(field)) {
        kept[field] = given[field];
      }
    }
    return kept;
  }

  static void check_error(const json& expected, const json& given) {
    CHECK(given["data"]["kind"] == expected["kind"]);
    CHECK(given["code"] == expected["code"]);
    CHECK(given["message"] == expected["message"]);
    const json data = expected.value("data", json::object());
    CHECK(difference(data, only_expected(data, given["data"])) == "");
  }

  void check_progress(const json& step) {
    const auto as_expected = [&](const std::vector<std::int64_t>& nodes) {
      if (step.contains("last")) {
        return !nodes.empty() && nodes.back() == step["last"] &&
               std::ranges::adjacent_find(nodes, std::ranges::greater_equal()) == nodes.end();
      }
      return json(nodes) == step["nodes"];
    };
    Taken& taken = *taken_.at(step["progress"]);
    const auto deadline = std::chrono::steady_clock::now() + patience_;
    const bool is_over =
        outcomes_.at(step["progress"]).wait_for(milliseconds(0)) == std::future_status::ready;
    while (!(is_over ? taken.finished() : as_expected(taken.nodes())) &&
           std::chrono::steady_clock::now() < deadline) {
      std::this_thread::sleep_for(milliseconds(1));
    }
    CHECK_MESSAGE(as_expected(taken.nodes()), json(taken.nodes()).dump().substr(0, 400));
    if (is_over) {
      // Nor has anything come since.
      CHECK_FALSE(searches_.at(step["progress"])->next_progress(milliseconds(0)).has_value());
    }
  }

  const json& setups_;
  FakeEngine engine_;
  std::optional<ugi::Session> session_;
  std::map<std::string, std::shared_ptr<ugi::Search>> searches_;
  std::map<std::string, std::unique_ptr<Taken>> taken_;
  std::map<std::string, std::shared_future<json>> outcomes_;
  std::map<std::string, json> ids_;
  milliseconds patience_ = seconds(5);
};

}  // namespace

TEST_CASE("the shared scenarios") {
  const json file = read_json("client/scenarios.json");
  REQUIRE(file["protocol"] == "0.1");
  for (const json& scenario : file["scenarios"]) {
    CAPTURE(scenario["id"].get<std::string>());
    Play play(file["setups"]);
    for (const json& step : scenario["steps"]) {
      play.step(step);
    }
  }
}
