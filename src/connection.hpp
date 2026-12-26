// One session: its open requests, and the threads that read, write and end it.

#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <types_json.hpp>
#include <unordered_map>
#include <vector>

#include "process.hpp"
#include "request.hpp"

namespace ugi::detail {

class Connection {
 public:
  using StderrSink = std::function<void(std::string_view)>;

  // Sends `initialize`. `process` is the stream itself if this library started the engine.
  Connection(std::unique_ptr<Stream> stream, Process* process, const StartOptions& options);
  Connection(const Connection&) = delete;
  Connection& operator=(const Connection&) = delete;
  ~Connection() = default;

  const std::shared_ptr<Request>& opening() const { return opening_; }

  // Puts a request in line. Throws std::invalid_argument if the params do not fit.
  std::shared_ptr<Request> send(Method method, const json& params = nullptr);

  // Fails the call if it is open still. The answer may come later, and is dropped then.
  void give_up(Request& request, const End& why) noexcept;

  // The call is finished when the engine has ended.
  std::shared_ptr<Request> close();

  // Waits for the end of the engine, after close(). To be called once, before the last owner lets
  // go.
  void join();

  // Whether join() returns at once.
  bool is_gone();

  // Closes, and leaves it to the end of the program to join. The program's function for the
  // standard error is not called any more.
  static void let_go(std::shared_ptr<Connection> connection) noexcept;

 private:
  void start_streaming(void (Connection::*work)());

  // Each on a thread of its own.
  void read_messages();
  void read_stderr();
  void write_messages();
  void watch_process();
  void supervise();

  void take(std::string_view line);
  std::shared_ptr<Request> find(std::int64_t id);
  void end(const End& why);
  void leave_locked();

  const std::unique_ptr<Stream> stream_;
  Process* const process_;
  std::mutex stderr_mutex_;  // Held while the function below runs.
  StderrSink on_stderr_;
  std::shared_ptr<Request> opening_;
  std::atomic<std::int64_t> next_id_ = 1;

  std::mutex mutex_;
  std::condition_variable changed_;
  std::unordered_map<std::int64_t, std::shared_ptr<Request>> open_;
  std::deque<std::string> outgoing_;
  std::optional<End> over_;  // Why nothing can be asked any more.
  bool introduced_ = false;  // `initialize` has its answer. Before that the engine gets no `quit`.
  bool leaving_ = false;     // The last message is in line, and the engine has to end.
  bool ended_ = false;       // The process has ended, if there is one.
  int streaming_ = 0;        // How many threads still read or write.
  bool gone_ = false;        // The engine has ended, and nobody reads or writes any more.
  ExitCode exit_code_;       // Of the engine that is gone.
  std::vector<std::shared_ptr<Request>> closing_;

  std::vector<std::thread> threads_;
  std::thread supervisor_;  // Joins the others.
};

}  // namespace ugi::detail
