// A small engine for the tests, started as a real program. It knows no rules of the game. How it
// behaves is its first argument.

#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <nlohmann/json.hpp>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace {

using nlohmann::json;

// Starts another program that holds the pipes of this one for five seconds.
void leave_a_child(const char* program) {
#ifdef _WIN32
  _spawnl(_P_NOWAIT, program, "engine", "child", nullptr);
#else
  static_cast<void>(program);
  if (::fork() == 0) {
    std::this_thread::sleep_for(std::chrono::seconds(5));
    std::_Exit(0);
  }
#endif
}

int process_id() {
#ifdef _WIN32
  return _getpid();
#else
  return static_cast<int>(::getpid());
#endif
}

void send(const json& message) {
  std::cout << message.dump() + "\n" << std::flush;
}

void answer(const json& request, const json& result) {
  send({{"jsonrpc", "2.0"}, {"id", request["id"]}, {"result", result}});
}

void tell_progress(const json& search, int nodes) {
  send({{"jsonrpc", "2.0"},
        {"method", "progress"},
        {"params", {{"search", search["id"]}, {"stats", {{"nodes", nodes}}}}}});
}

class Engine {
 public:
  Engine(const char* program, std::vector<std::string> args)
      : program_(program),
        behaviour_(args.empty() ? "good" : args.front()),
        args_(std::move(args)) {}

  int run() {
    if (behaviour_ == "child") {
      std::this_thread::sleep_for(std::chrono::seconds(5));
      return 0;
    }
    std::string line;
    while (std::getline(std::cin, line)) {
      const json message = json::parse(line);
      if (behaviour_ == "late" && message["method"] != "initialize") {
        read_.push_back(
            {message["method"], message.value("params", json::object()).value("seed", 0)});
        continue;
      }
      if (message["method"] == "quit") {
        if (behaviour_ == "stubborn" || behaviour_ == "deaf to quit") {
          continue;
        }
        return 0;
      }
      take(message);
    }
    if (behaviour_ == "stubborn") {
      std::this_thread::sleep_for(std::chrono::minutes(10));
    }
    return behaviour_ == "late" && !has_read_all() ? 1 : 0;
  }

 private:
  // 200 searches in their order, then `quit`, and nothing else?
  bool has_read_all() const {
    json expected = json::array();
    for (int seed = 1; seed <= 200; ++seed) {
      expected.push_back({"search", seed});
    }
    expected.push_back({"quit", 0});
    return read_ == expected;
  }

  void take(const json& message) {
    const std::string method = message["method"];
    if (method == "initialize") {
      initialize(message);
    } else if (method == "search") {
      search(message);
    } else if (method == "stop") {
      if (!running_.is_null()) {
        answer(running_, {{"move", "P*e3"}});
      }
      answer(message, {{"stopped", !std::exchange(running_, json()).is_null()}});
    } else {
      answer(message, json::object());
    }
  }

  void initialize(const json& message) {
    if (behaviour_ == "talkative") {
      const std::string line(1023, 'e');
      for (int i = 0; i < 10 * 1024; ++i) {
        std::fputs((line + "\n").c_str(), stderr);
      }
    }
    if (behaviour_ == "leaving a child") {
      leave_a_child(program_);
    } else if (behaviour_ == "never answering") {
      while (true) {  // Its process id, again and again.
        std::cerr << process_id() << '\n' << std::flush;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
      }
    }
    // The process id, the folder, a variable and the arguments stand where a test can read them.
    const char* const variable = std::getenv("UGI_TEST_VARIABLE");
    answer(message, {{"version", "0.1"},
                     {"engine",
                      {{"name", "Test engine"},
                       {"version", std::to_string(process_id())},
                       {"author", std::filesystem::current_path().string()},
                       {"url", variable != nullptr ? variable : "none"}}},
                     {"rules", {{{"format", "advanced"}, {"ruleset", "ligungi-0.26"}}}},
                     {"limits", {"timeMs"}},
                     {"features", json::array()},
                     {"options",
                      {{{"name", "args"},
                        {"type", "choice"},
                        {"default", ""},
                        {"choices", args_.empty() ? std::vector<std::string>{""} : args_}}}}});
    if (behaviour_ == "nonsense") {
      std::cout << "thinking...\n" << std::flush;
      behaviour_ = "stubborn";
    } else if (behaviour_ == "leaving") {
      std::exit(0);
    } else if (behaviour_ == "closing its input" || behaviour_ == "closing its output") {
      std::fclose(behaviour_ == "closing its input" ? stdin : stdout);
      std::this_thread::sleep_for(std::chrono::minutes(10));
    } else if (behaviour_ == "late") {
      std::this_thread::sleep_for(std::chrono::milliseconds(300));
    } else if (behaviour_ == "reading nothing") {
      std::this_thread::sleep_for(std::chrono::minutes(10));
    } else if (behaviour_ == "reading late") {
      for (int i = 0; i < 16; ++i) {
        send({{"jsonrpc", "2.0"}, {"method", "x-noise"}, {"x-pad", std::string(65536, 'a')}});
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }
  }

  void search(const json& message) {
    if (!running_.is_null()) {
      send({{"jsonrpc", "2.0"},
            {"id", message["id"]},
            {"error", {{"code", 7}, {"message", "one at a time"}, {"data", {{"kind", "busy"}}}}}});
      return;
    }
    if (behaviour_ == "leaving a child") {
      tell_progress(message, 1);
      std::exit(3);
    }
#ifndef _WIN32
    if (behaviour_ == "killing itself") {
      std::raise(SIGKILL);
    }
#endif
    if (behaviour_ == "flooding") {
      for (int nodes = 1; nodes <= 20000; ++nodes) {
        tell_progress(message, nodes);
      }
    } else {
      tell_progress(message, 1);
      tell_progress(message, 2);
    }
    if (behaviour_ == "crashing") {
      std::cerr << "out of ideas" << std::flush;
      std::exit(3);
    }
    if (message["params"]["limits"].contains("infinite")) {
      running_ = message;
      return;
    }
    if (behaviour_ == "leaving after a result") {
      // While the library is busy with this, the result is written and the program ends.
      send({{"jsonrpc", "2.0"}, {"method", "x-noise"}, {"params", std::vector<int>(400'000)}});
    }
    answer(message, {{"move", "P*e3"}, {"stats", {{"nodes", 3}}}});
    if (behaviour_ == "leaving after a result") {
      std::exit(0);
    }
  }

  const char* program_;
  std::string behaviour_;
  std::vector<std::string> args_;
  json running_;  // The search that waits for `stop`.
  json read_ = json::array();
};

}  // namespace

int main(int argc, char** argv) {
  std::ios::sync_with_stdio(false);
  return Engine(argv[0], {argv + 1, argv + argc}).run();
}
