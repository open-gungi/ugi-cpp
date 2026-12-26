// Engines that run as real programs: P1 to P17 of spec/client/client.md.

#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#include "support.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <csignal>
#endif

namespace {

using std::chrono::milliseconds;
using std::chrono::seconds;
using std::chrono::steady_clock;

const std::string kEngine = UGI_TEST_ENGINE;
const ugi::Rules kRules{.format = ugi::Format::advanced, .ruleset = "ligungi-0.26"};
const ugi::SearchParams kSearch{.rules = kRules, .position = {}, .limits = {.time_ms = 1000}};
const ugi::SearchParams kEndlessSearch{
    .rules = kRules, .position = {}, .limits = {.infinite = true}};

ugi::Session start(const std::vector<std::string>& args, ugi::StartOptions options = {}) {
  return ugi::start(kEngine, args, std::move(options)).wait();
}

// The test engine gives its process id as its version.
int process_id(const ugi::Session& session) {
  return std::stoi(*session.info().engine.version);
}

bool is_running(int process_id) {
#ifdef _WIN32
  const HANDLE process =
      ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(process_id));
  DWORD code = 0;
  const bool running =
      process != nullptr && ::GetExitCodeProcess(process, &code) != 0 && code == STILL_ACTIVE;
  ::CloseHandle(process);
  return running;
#else
  return ::kill(process_id, 0) == 0;
#endif
}

template <class Work>
milliseconds time_of(Work work) {
  const auto begin = steady_clock::now();
  work();
  return std::chrono::duration_cast<milliseconds>(steady_clock::now() - begin);
}

template <class Waited>
ugi::SessionError failure_of(const Waited& call) {
  try {
    call.wait();
  } catch (const ugi::SessionError& error) {
    return error;
  }
  FAIL("the call has not failed");
  throw;
}

// 200 searches, each with a message of more than 10 KiB.
std::vector<ugi::Search> search_much(const ugi::Session& session) {
  ugi::SearchParams params = kSearch;
  params.game = std::string(std::size_t{10} * 1024, 'a');
  std::vector<ugi::Search> searches;
  for (int seed = 1; seed <= 200; ++seed) {
    params.seed = seed;
    searches.push_back(session.search(params));
  }
  return searches;
}

}  // namespace

TEST_CASE("P1: an engine that behaves well") {
  const Limit limit(seconds(10));
  const ugi::Session session = start({"good"});
  const int engine = process_id(session);
  CHECK(session.info().engine.name == "Test engine");

  const ugi::Search search = session.search(kEndlessSearch);
  CHECK(search.next_progress()->stats->nodes == 1);
  CHECK(search.next_progress()->stats->nodes == 2);
  CHECK_FALSE(search.done());
  const auto stop = search.stop();
  CHECK(search.wait().move == "P*e3");
  CHECK(stop.wait().stopped);
  CHECK_FALSE(search.next_progress().has_value());

  CHECK(is_running(engine));
  CHECK(session.close().wait() == 0);
  CHECK_FALSE(is_running(engine));
}

TEST_CASE("P2: 10 MiB on standard error") {
  const Limit limit(seconds(10));
  std::size_t bytes = 0;
  {
    const auto count = [&](std::string_view text) { bytes += text.size(); };
    const ugi::Session session = start({"talkative"}, {.on_stderr = count});
    session.ping().wait();
  }
  // Windows may write the end of each line as two characters.
  CHECK(bytes >= std::size_t{10} * 1024 * 1024);
  start({"talkative"}).ping().wait();
}

TEST_CASE("P3: 20,000 messages of progress, and nobody takes them") {
  const Limit limit(seconds(10));
  const ugi::Session session = start({"flooding"});
  CHECK(session.search(kSearch).wait().stats->nodes == 3);
}

TEST_CASE("P4: both sides write a lot at the same time") {
  const Limit limit(seconds(10));
  const ugi::Session session = start({"reading late"});
  session.set_options({{"book", std::string(std::size_t{900} * 1024, 'a')}}).wait();
}

TEST_CASE("P5: the engine crashes during a search") {
  const Limit limit(seconds(10));
  std::string last_words;
  const ugi::Session session =
      start({"crashing"}, {.on_stderr = [&](std::string_view text) { last_words += text; }});
  const ugi::Search search = session.search(kSearch);
  try {
    search.wait();
    FAIL("the search has not failed");
  } catch (const ugi::SessionError& error) {
    CHECK(error.why() == ugi::Failure::ended);
    CHECK(error.exit_code() == 3);
  }
  CHECK(last_words == "out of ideas");
  CHECK(search.next_progress()->stats->nodes == 1);
  const auto later = session.ping();
  CHECK(later.done());
  CHECK(failure_of(later).why() == ugi::Failure::ended);
  CHECK(failure_of(later).exit_code() == 3);
}

TEST_CASE("P6: an engine that does not want to end") {
  const Limit limit(seconds(10));
  const ugi::Session session = start({"stubborn"});
  const int engine = process_id(session);
  CHECK(time_of([&] { session.close().wait(); }) < seconds(5));
  CHECK_FALSE(is_running(engine));
}

TEST_CASE("P6: the same after nonsense") {
  const Limit limit(seconds(10));
  const ugi::Session session = start({"nonsense"});
  const int engine = process_id(session);
  CHECK(failure_of(session.ping()).why() == ugi::Failure::broken);
  CHECK(time_of([&] { session.close().wait(); }) < seconds(5));
  CHECK_FALSE(is_running(engine));
}

TEST_CASE("P7: arguments arrive as they are") {
  const Limit limit(seconds(10));
  const std::vector<std::string> args{"a b", "\"",     "*",       "$HOME", "",     "%PATH%",
                                      "\\",  "a\\\"b", "a b\\\\", "'",     "a\tb", "^&|<>"};
  const ugi::Session session = start(args);
  CHECK(session.info().options.at(0).choices == args);
}

TEST_CASE("P8: a program that does not exist") {
  const Limit limit(seconds(10));
  try {
    ugi::start("no-such-engine", {"a"}).wait();
    FAIL("it has started");
  } catch (const std::system_error& error) {
    CHECK(std::string(error.what()).find("no-such-engine") != std::string::npos);
  }
  CHECK_THROWS_AS(ugi::start(std::string("a\0b", 3)).wait(), std::invalid_argument);
}

TEST_CASE("P9: eight threads at once") {
  const Limit limit(seconds(10));
  const ugi::Session session = start({"good"});
  std::atomic<int> answered = 0;
  std::vector<std::thread> threads;
  for (int i = 0; i < 8; ++i) {
    threads.emplace_back([&] {
      std::vector<ugi::Call<void>> calls;
      for (int j = 0; j < 100; ++j) {
        calls.push_back(session.ping());
      }
      for (const auto& call : calls) {
        call.wait();
        ++answered;
      }
    });
  }
  for (auto& thread : threads) {
    thread.join();
  }
  CHECK(answered == 800);
}

TEST_CASE("P10: a result, and the end right behind it") {
  const Limit limit(seconds(10));
  const ugi::Session session = start({"leaving after a result"});
  const ugi::Search search = session.search(kSearch);
  const auto ping = session.ping();
  CHECK(search.wait().move == "P*e3");
  CHECK(failure_of(ping).why() == ugi::Failure::ended);
  CHECK(failure_of(ping).exit_code() == 0);
}

TEST_CASE("P11: an engine that reads nothing") {
  const Limit limit(seconds(10));
  const ugi::Session session = start({"reading nothing"});
  const int engine = process_id(session);
  std::vector<ugi::Call<void>> calls;
  for (int i = 0; i < 200; ++i) {
    calls.push_back(session.set_options({{"book", std::string(std::size_t{10} * 1024, 'a')}}));
  }
  CHECK(time_of([&] { session.close().wait(); }) < seconds(5));
  CHECK(failure_of(calls.back()).why() == ugi::Failure::closed);
  CHECK_FALSE(is_running(engine));
}

TEST_CASE("P12: two engines at once") {
  const Limit limit(seconds(10));
  // The first ends at the end of its input alone. It would not see that if the second had inherited
  // the other end of it.
  const ugi::Session first = start({"deaf to quit"});
  const ugi::Session second = start({"good"});
  CHECK(first.close().wait() == 0);
  second.ping().wait();
  CHECK(second.close().wait() == 0);
}

TEST_CASE("P13: an engine that has gone unnoticed") {
  const Limit limit(seconds(10));
  const ugi::Session session = start({"leaving"});
  std::this_thread::sleep_for(milliseconds(200));
  CHECK(failure_of(session.ping()).why() == ugi::Failure::ended);
}

TEST_CASE("P13: an engine that takes nothing any more") {
  const Limit limit(seconds(10));
  const ugi::Session session = start({"closing its input"});
  const int engine = process_id(session);
  std::this_thread::sleep_for(milliseconds(200));
  CHECK(failure_of(session.ping()).why() == ugi::Failure::ended);
  CHECK_FALSE(is_running(engine));
}

TEST_CASE("P14: an engine that ends at the end of its input alone") {
  const Limit limit(seconds(10));
  CHECK(start({"deaf to quit"}).close().wait() == 0);
}

TEST_CASE("P15: the session goes away") {
  const Limit limit(seconds(10));
  int engine = 0;
  {
    const ugi::Session session = start({"good"});
    engine = process_id(session);
    CHECK(is_running(engine));
  }
  CHECK_FALSE(is_running(engine));

  {
    // Another session takes its place.
    ugi::Session session = start({"good"});
    engine = process_id(session);
    session = start({"good"});
    CHECK_FALSE(is_running(engine));
    engine = process_id(session);
    session.ping().wait();
  }
  CHECK_FALSE(is_running(engine));
}

TEST_CASE("P16: quit behind what waits") {
  const Limit limit(seconds(10));
  const ugi::Session session = start({"late"});
  const auto searches = search_much(session);
  CHECK(session.close().wait() == 0);
}

TEST_CASE("P17: an engine that never reads again") {
  const Limit limit(seconds(10));
  const ugi::Session session = start({"reading nothing"});
  const int engine = process_id(session);
  const auto searches = search_much(session);
  ugi::ExitCode exit_code;
  const auto time = time_of([&] { exit_code = session.close().wait(); });
  CHECK(exit_code == std::nullopt);
  CHECK(time >= milliseconds(1900));
  CHECK(time <= seconds(5));
  CHECK_FALSE(is_running(engine));
  for (const ugi::Search& search : searches) {
    CHECK(failure_of(search).why() == ugi::Failure::closed);
  }
}
