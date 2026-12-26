// What a call waits for.

#pragma once

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <ugi/client.hpp>
#include <variant>

namespace ugi::detail {

enum class Method { initialize, ping, set_options, legal_moves, search, stop, ponder_hit, close };

struct Nothing {};

using Result =
    std::variant<Nothing, InitializeResult, LegalMovesResult, SearchResult, StopResult, ExitCode>;

// How a call ends without an answer from the engine.
struct End {
  Failure why;
  std::string message;
  ExitCode exit_code = std::nullopt;
};

using Outcome = std::variant<Result, Error, End>;

// Shared by the call, which waits, and the connection, which finishes it.
class Request {
 public:
  Request(Method method, std::int64_t id) : method_(method), id_(id) {}

  Method method() const { return method_; }
  std::int64_t id() const { return id_; }

  // False if the call has an outcome already, which it keeps.
  bool finish(Outcome outcome);
  bool done() const;

  // False if the limit passes before there is an outcome.
  bool wait(std::chrono::milliseconds limit) const;

  // Waits for the outcome, and throws it if it is a failure.
  const Result& result() const;

  // Dropped if the call has an outcome already. `bytes` is the length of its message.
  void add_progress(Progress progress, std::size_t bytes);

  // Waits for progress. Empty if the limit passes, or if there is an outcome and no progress left.
  std::optional<Progress> take_progress(std::optional<std::chrono::milliseconds> limit);

 private:
  struct Waiting {
    Progress progress;
    std::size_t bytes;
  };

  const Method method_;
  const std::int64_t id_;
  mutable std::mutex mutex_;
  mutable std::condition_variable changed_;
  bool done_ = false;
  Outcome outcome_;  // Never changes once it is there.
  std::deque<Waiting> progress_;
  std::size_t progress_bytes_ = 0;
};

}  // namespace ugi::detail
