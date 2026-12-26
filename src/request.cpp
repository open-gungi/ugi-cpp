#include "request.hpp"

#include <algorithm>
#include <utility>

namespace ugi::detail {
namespace {

constexpr std::size_t kMostProgress = 64;
constexpr std::size_t kMostProgressBytes = std::size_t{16} * 1024 * 1024;

// A program may give any limit, but the clock cannot count that far.
constexpr std::chrono::milliseconds kLongestWait = std::chrono::hours(24 * 365);

}  // namespace

bool Request::finish(Outcome outcome) {
  const std::scoped_lock lock(mutex_);
  if (done_) {
    return false;
  }
  outcome_ = std::move(outcome);
  done_ = true;
  changed_.notify_all();
  return true;
}

bool Request::done() const {
  const std::scoped_lock lock(mutex_);
  return done_;
}

bool Request::wait(std::chrono::milliseconds limit) const {
  std::unique_lock lock(mutex_);
  return changed_.wait_for(lock, std::min(limit, kLongestWait), [this] { return done_; });
}

const Result& Request::result() const {
  std::unique_lock lock(mutex_);
  changed_.wait(lock, [this] { return done_; });
  if (const auto* error = std::get_if<Error>(&outcome_)) {
    throw EngineError(*error);
  }
  if (const auto* end = std::get_if<End>(&outcome_)) {
    throw SessionError(end->why, end->message, end->exit_code);
  }
  return std::get<Result>(outcome_);
}

void Request::add_progress(Progress progress, std::size_t bytes) {
  const std::scoped_lock lock(mutex_);
  if (done_) {
    return;
  }
  while (progress_.size() >= kMostProgress ||
         (!progress_.empty() && progress_bytes_ + bytes > kMostProgressBytes)) {
    progress_bytes_ -= progress_.front().bytes;
    progress_.pop_front();
  }
  progress_.push_back({std::move(progress), bytes});
  progress_bytes_ += bytes;
  changed_.notify_all();
}

std::optional<Progress> Request::take_progress(std::optional<std::chrono::milliseconds> limit) {
  std::unique_lock lock(mutex_);
  const auto ready = [this] { return done_ || !progress_.empty(); };
  if (limit) {
    changed_.wait_for(lock, std::min(*limit, kLongestWait), ready);
  } else {
    changed_.wait(lock, ready);
  }
  if (progress_.empty()) {
    return std::nullopt;
  }
  std::optional<Progress> oldest(std::in_place);
  *oldest = std::move(progress_.front().progress);  // To construct it so, GCC 13 warns of nothing.
  progress_bytes_ -= progress_.front().bytes;
  progress_.pop_front();
  return oldest;
}

}  // namespace ugi::detail
