// The messages of the protocol: what is written, what may be read.

#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <types_json.hpp>
#include <variant>

#include "request.hpp"

namespace ugi::detail {

inline constexpr std::string_view kVersion = "0.1";

// In bytes, without the end of the line.
inline constexpr std::size_t kLongestMessage = std::size_t{1024} * 1024;

// A value that the protocol does not allow. The text says where it is and what is wrong.
class Unfit : public std::runtime_error {
 public:
  explicit Unfit(const std::string& problem) : Unfit("", problem) {}
  Unfit(const std::string& place, const std::string& problem)
      : std::runtime_error((place.empty() ? "the message" : place) + " " + problem),
        place_(place),
        problem_(problem) {}

  // The same problem, seen from around the value.
  Unfit inside(const std::string& outer) const {
    const bool plain = place_.empty() || place_.front() == '[';
    return {outer + (plain ? "" : ".") + place_, problem_};
  }

 private:
  std::string place_;
  std::string problem_;
};

// Null for a method without params. Throws std::invalid_argument if the params do not fit.
std::string write_request(std::int64_t id, Method method, const json& params);
std::string write_quit();

struct IncomingProgress {
  std::int64_t search;
  Progress progress;
};

struct Response {
  std::int64_t id;
  std::variant<json, Error> answer;
};

// A notification that this library does not know.
struct Unknown {};

using Message = std::variant<Unknown, IncomingProgress, Response>;

// These throw Unfit.
Message read_message(std::string_view line);
Result read_result(Method method, json value);

}  // namespace ugi::detail
