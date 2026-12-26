#include "connection.hpp"

#include <exception>
#include <utility>

#include "messages.hpp"

namespace ugi::detail {
namespace {

using std::chrono::steady_clock;

constexpr std::chrono::seconds kGrace{2};
constexpr std::size_t kPiece = std::size_t{64} * 1024;

// The start of what an engine sent, fit to be shown.
std::string quote(std::string_view line) {
  constexpr std::size_t kLongest = 100;
  const std::string start =
      json(line.substr(0, kLongest)).dump(-1, ' ', false, json::error_handler_t::replace);
  return line.size() > kLongest ? start + "..." : start;
}

// Puts messages together from the pieces in which they arrive.
class Lines {
 public:
  template <class Take>
  void add(std::string_view piece, Take take) {
    while (true) {
      const std::size_t length = piece.find('\n');
      line_.append(piece.substr(0, length));
      const std::size_t ending = line_.ends_with('\r') ? 1 : 0;
      require_length(line_.size() - ending);
      if (length == std::string_view::npos) {
        return;
      }
      line_.resize(line_.size() - ending);
      if (!line_.empty()) {
        take(std::string_view(line_));
      }
      line_.clear();
      piece.remove_prefix(length + 1);
    }
  }

  const std::string& current() const { return line_; }

 private:
  static void require_length(std::size_t length) {
    if (length > kLongestMessage) {
      throw Unfit("is longer than 1 MiB");
    }
  }

  std::string line_;
};

}  // namespace

Connection::Connection(std::unique_ptr<Stream> stream, Process* process, StderrSink on_stderr,
                       const ClientInfo& client)
    : stream_(std::move(stream)), process_(process), on_stderr_(std::move(on_stderr)) {
  opening_ = send(Method::initialize,
                  InitializeParams{.versions = {std::string(kVersion)}, .client = client});
  const SignalsBlocked blocked;
  try {
    start_thread(&Connection::read_messages);
    start_thread(&Connection::write_messages);
    if (process_ != nullptr) {
      start_thread(&Connection::read_stderr);
    }
    supervisor_ = std::thread(&Connection::supervise, this);
  } catch (const std::system_error&) {
    close();
    stream_->cancel();
    for (auto& thread : streaming_) {
      thread.join();
    }
    throw;
  }
}

void Connection::start_thread(void (Connection::*work)()) {
  {
    const std::scoped_lock lock(mutex_);
    ++busy_;
  }
  streaming_.emplace_back([this, work] {
    (this->*work)();
    const std::scoped_lock lock(mutex_);
    --busy_;
    changed_.notify_all();
  });
}

std::shared_ptr<Request> Connection::send(Method method, const json& params) {
  const std::int64_t id = next_id_++;
  auto request = std::make_shared<Request>(method, id);
  std::string line = write_request(id, method, params);
  if (line.size() > kLongestMessage) {
    request->finish(End{Failure::too_long, "the request is longer than 1 MiB"});
    return request;
  }
  line += '\n';

  const std::scoped_lock lock(mutex_);
  if (over_) {
    request->finish(*over_);
    return request;
  }
  open_.emplace(id, request);
  if (!leaving_) {
    outgoing_.push_back(std::move(line));
    changed_.notify_all();
  }
  return request;
}

void Connection::give_up(Request& request, const End& why) noexcept {
  try {
    if (request.finish(why) && request.method() == Method::search) {
      send(Method::stop, StopParams{.search = request.id(), .discard = true});
    }
  } catch (const std::exception&) {
    // Without memory for the message there is nothing to be done: the engine searches on.
  }
}

std::shared_ptr<Request> Connection::close() {
  end(End{Failure::closed, "the session was closed"});
  auto request = std::make_shared<Request>(Method::close, 0);
  const std::scoped_lock lock(mutex_);
  if (gone_) {
    request->finish(Result(exit_code_));
  } else {
    closing_.push_back(request);
  }
  return request;
}

void Connection::close_and_wait() {
  close();
  supervisor_.join();
}

void Connection::end(const End& why) {
  std::unordered_map<std::int64_t, std::shared_ptr<Request>> open;
  {
    const std::scoped_lock lock(mutex_);
    if (over_) {
      return;
    }
    over_ = why;
    open.swap(open_);
    leave(lock);
  }
  for (const auto& [id, request] : open) {
    request->finish(why);
  }
}

void Connection::leave(const std::scoped_lock<std::mutex>& /*lock*/) {
  if (!leaving_) {
    leaving_ = true;
    if (introduced_) {
      outgoing_.push_back(write_quit() + '\n');
    }
    changed_.notify_all();
  }
}

void Connection::read_messages() {
  std::vector<char> buffer(kPiece);
  Lines lines;
  bool listening = true;
  while (true) {
    std::size_t length = 0;
    try {
      length = stream_->read(buffer);
    } catch (const std::exception&) {
      length = 0;
    }
    if (length == 0) {
      break;
    }
    // A broken engine is read on, so that it can come to its end, but not listened to.
    if (listening) {
      try {
        lines.add({buffer.data(), length}, [this](std::string_view line) { take(line); });
      } catch (const Unfit& unfit) {
        end(End{Failure::broken, "the engine broke the protocol: " + std::string(unfit.what()) +
                                     ": " + quote(lines.current())});
        listening = false;
      }
    }
  }
  const std::scoped_lock lock(mutex_);
  leave(lock);
}

void Connection::read_stderr() {
  std::vector<char> buffer(kPiece);
  while (const std::size_t length = process_->read_stderr(buffer)) {
    if (on_stderr_) {
      on_stderr_({buffer.data(), length});
    }
  }
}

void Connection::write_messages() {
  while (true) {
    std::string line;
    {
      std::unique_lock lock(mutex_);
      changed_.wait(lock, [this] { return leaving_ || !outgoing_.empty(); });
      if (outgoing_.empty()) {
        break;
      }
      line = std::move(outgoing_.front());
      outgoing_.pop_front();
    }
    bool written = false;
    try {
      written = stream_->write(line);
    } catch (const std::exception&) {
      written = false;
    }
    if (!written) {
      const std::scoped_lock lock(mutex_);
      leave(lock);
      break;
    }
  }
  stream_->close_input();
}

void Connection::supervise() {
  std::unique_lock lock(mutex_);
  changed_.wait(lock, [this] { return leaving_; });
  const auto deadline = steady_clock::now() + kGrace;
  const bool finished = changed_.wait_until(lock, deadline, [this] { return busy_ == 0; });
  lock.unlock();

  const ExitCode exit_code = process_ != nullptr ? process_->reap(deadline) : ExitCode();
  if (!finished) {
    stream_->cancel();
  }
  for (auto& thread : streaming_) {
    thread.join();
  }

  std::string message = "the engine ended";
  if (exit_code) {
    message += " with exit code " + std::to_string(*exit_code);
  }
  end(End{Failure::ended, message, exit_code});

  lock.lock();
  gone_ = true;
  exit_code_ = exit_code;
  for (const auto& request : closing_) {
    request->finish(Result(exit_code));
  }
}

std::shared_ptr<Request> Connection::find(std::int64_t id) {
  const std::scoped_lock lock(mutex_);
  const auto request = open_.find(id);
  if (request == open_.end()) {
    throw Unfit("answers no open request");
  }
  return request->second;
}

void Connection::take(std::string_view line) {
  Message message = read_message(line);
  if (auto* progress = std::get_if<IncomingProgress>(&message)) {
    const auto request = find(progress->search);
    if (request->method() != Method::search) {
      throw Unfit("tells the progress of what is no search");
    }
    request->add_progress(std::move(progress->progress));
  }
  if (auto* response = std::get_if<Response>(&message)) {
    const auto request = find(response->id);
    const auto* error = std::get_if<Error>(&response->answer);
    Outcome outcome = error != nullptr ? Outcome(*error)
                                       : read_result(request->method(),
                                                     std::move(std::get<json>(response->answer)));
    {
      const std::scoped_lock lock(mutex_);
      open_.erase(response->id);
      introduced_ = true;  // The first answer is that to `initialize`.
    }
    request->finish(std::move(outcome));
    if (error != nullptr && request->method() == Method::initialize) {
      close();
    }
  }
}

}  // namespace ugi::detail
