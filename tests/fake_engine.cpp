#include "fake_engine.hpp"

#include <algorithm>
#include <utility>

class FakeEngine::LibraryEnd : public ugi::Stream {
 public:
  explicit LibraryEnd(std::shared_ptr<Wire> wire) : wire_(std::move(wire)) {}

  std::size_t read(std::span<char> buffer) override {
    std::unique_lock lock(wire_->mutex);
    wire_->changed.wait(lock, [&] {
      return wire_->cancelled || wire_->output_ended || !wire_->to_library.empty();
    });
    const std::size_t length = std::min(buffer.size(), wire_->to_library.size());
    wire_->to_library.copy(buffer.data(), length);
    wire_->to_library.erase(0, length);
    return length;
  }

  bool write(std::string_view bytes) override {
    std::unique_lock lock(wire_->mutex);
    wire_->changed.wait(lock, [&] { return wire_->cancelled || wire_->takes_input; });
    wire_->to_engine += bytes;
    wire_->changed.notify_all();
    return !wire_->cancelled;
  }

  void close_input() override {
    const std::scoped_lock lock(wire_->mutex);
    wire_->input_closed = true;
    wire_->changed.notify_all();
  }

  void cancel() override {
    const std::scoped_lock lock(wire_->mutex);
    wire_->cancelled = true;
    wire_->changed.notify_all();
  }

 private:
  std::shared_ptr<Wire> wire_;
};

std::unique_ptr<ugi::Stream> FakeEngine::stream() {
  return std::make_unique<LibraryEnd>(wire_);
}

std::optional<std::string> FakeEngine::read(std::chrono::milliseconds limit) {
  std::unique_lock lock(wire_->mutex);
  std::size_t end = std::string::npos;
  wire_->changed.wait_for(lock, limit, [&] {
    end = wire_->to_engine.find('\n');
    return end != std::string::npos;
  });
  if (end == std::string::npos) {
    return std::nullopt;
  }
  std::string line = wire_->to_engine.substr(0, end);
  wire_->to_engine.erase(0, end + 1);
  return line;
}

bool FakeEngine::input_closed(std::chrono::milliseconds limit) {
  std::unique_lock lock(wire_->mutex);
  return wire_->changed.wait_for(lock, limit, [&] { return wire_->input_closed; });
}

void FakeEngine::write(std::string_view bytes) {
  const std::scoped_lock lock(wire_->mutex);
  wire_->to_library += bytes;
  wire_->changed.notify_all();
}

void FakeEngine::end_output() {
  const std::scoped_lock lock(wire_->mutex);
  wire_->output_ended = true;
  wire_->changed.notify_all();
}

void FakeEngine::take_input(bool takes) {
  const std::scoped_lock lock(wire_->mutex);
  wire_->takes_input = takes;
  wire_->changed.notify_all();
}
