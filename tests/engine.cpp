// A small engine for the tests, started as a real program. It knows no rules of the game. How it
// behaves is its first argument.

#include <chrono>
#include <cstdio>
#include <cstdlib>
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
  explicit Engine(std::vector<std::string> args)
      : behaviour_(args.empty() ? "good" : args.front()), args_(std::move(args)) {}

  int run() {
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
    // The process id and the arguments stand where a test can read them.
    answer(message,
           {{"version", "0.1"},
            {"engine", {{"name", "Test engine"}, {"version", std::to_string(process_id())}}},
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
    } else if (behaviour_ == "closing its input") {
      std::fclose(stdin);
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
    answer(message, {{"move", "P*e3"}, {"stats", {{"nodes", 3}}}});
    if (behaviour_ == "leaving after a result") {
      std::exit(0);
    }
  }

  std::string behaviour_;
  std::vector<std::string> args_;
  json running_;  // The search that waits for `stop`.
  json read_ = json::array();
};

}  // namespace

int main(int argc, char** argv) {
  std::ios::sync_with_stdio(false);
  return Engine({argv + 1, argv + argc}).run();
}
