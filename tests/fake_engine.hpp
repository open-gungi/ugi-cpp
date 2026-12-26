// An engine in memory, which the test itself plays.

#pragma once

#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <ugi/client.hpp>

class FakeEngine {
 public:
  // The library's end. To be asked for once.
  std::unique_ptr<ugi::Stream> stream();

  // The next line from the library, without its end. Empty if none comes in time.
  std::optional<std::string> read(std::chrono::milliseconds limit = std::chrono::seconds(5));
  bool input_closed(std::chrono::milliseconds limit = std::chrono::seconds(5));

  void write(std::string_view bytes);
  void end_output();

  // While it takes nothing, the library's writes stand still.
  void take_input(bool takes);

 private:
  struct Wire {
    std::mutex mutex;
    std::condition_variable changed;
    std::string to_engine;
    std::string to_library;
    bool takes_input = true;
    bool input_closed = false;
    bool output_ended = false;
    bool cancelled = false;
  };
  class LibraryEnd;

  std::shared_ptr<Wire> wire_ = std::make_shared<Wire>();
};
