// An engine that runs as a program: process_posix.cpp and process_windows.cpp.

#pragma once

#include <chrono>
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <ugi/client.hpp>
#include <vector>

namespace ugi::detail {

// Its destructor kills the program if it still runs.
class Process : public Stream {
 public:
  virtual std::size_t read_stderr(std::span<char> buffer) = 0;

  // Waits for the program to end, and kills it if it has not by the deadline.
  virtual ExitCode reap(std::chrono::steady_clock::time_point deadline) = 0;
};

// Throws std::system_error if the program cannot be started.
std::unique_ptr<Process> start_process(const std::string& command,
                                       const std::vector<std::string>& args);

// Threads that are started while this lives get no signals: these are for the program to handle.
class SignalsBlocked {
 public:
  SignalsBlocked();
  SignalsBlocked(const SignalsBlocked&) = delete;
  SignalsBlocked& operator=(const SignalsBlocked&) = delete;
  ~SignalsBlocked();

 private:
  struct State;
  std::unique_ptr<State> state_;
};

}  // namespace ugi::detail
