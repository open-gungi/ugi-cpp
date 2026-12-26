// An engine that runs as a program: process_posix.cpp and process_windows.cpp.

#pragma once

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

  // Waits until the program has ended, whoever holds its pipes. To be called once.
  virtual void wait_for_end() = 0;

  // Called on another thread than wait_for_end(). Does nothing if the program has ended.
  virtual void kill() = 0;

  // To be asked once wait_for_end() has returned.
  virtual ExitCode exit_code() const = 0;
};

// Throws std::system_error if the program cannot be started.
std::unique_ptr<Process> start_process(const std::string& command,
                                       const std::vector<std::string>& args,
                                       const StartOptions& options);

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
