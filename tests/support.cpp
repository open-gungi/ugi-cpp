#include "support.hpp"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <types_json.hpp>

using nlohmann::json;

namespace {

const char* name_of(ugi::Failure why) {
  switch (why) {
    case ugi::Failure::broken:
      return "broken";
    case ugi::Failure::ended:
      return "ended";
    case ugi::Failure::closed:
      return "closed";
    case ugi::Failure::timeout:
      return "timeout";
    case ugi::Failure::too_long:
      return "tooLong";
  }
  return "";
}

bool is_unknown(const std::string& field) {
  return field == "later" || field.starts_with("x-");
}

}  // namespace

Limit::Limit(std::chrono::seconds limit)
    : watch_([this, limit] {
        const auto deadline = std::chrono::steady_clock::now() + limit;
        while (!over_) {
          if (std::chrono::steady_clock::now() > deadline) {
            std::fputs("a test took too long\n", stderr);
            std::abort();
          }
          std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
      }) {}

Limit::~Limit() {
  over_ = true;
  watch_.join();
}

json read_json(const std::string& path_in_spec) {
  std::ifstream file(std::string(UGI_SPEC_DIR) + "/" + path_in_spec);
  if (!file) {
    throw std::runtime_error("cannot read " + path_in_spec);
  }
  return json::parse(file);
}

json outcome_of(const std::function<json()>& wait) {
  try {
    return {{"result", wait()}};
  } catch (const ugi::EngineError& error) {
    return {{"error", error.error()}};
  } catch (const ugi::SessionError& error) {
    return {{"fails", name_of(error.why())}};
  }
}

json answer(const ugi::Call<void>& call) {
  call.wait();
  return json::object();
}
json answer(const ugi::Call<ugi::LegalMovesResult>& call) {
  return call.wait();
}
json answer(const ugi::Call<ugi::StopResult>& call) {
  return call.wait();
}

std::string difference(const json& sent, const json& given) {
  if (sent.is_array() && given.is_array() && sent.size() == given.size()) {
    for (std::size_t i = 0; i < sent.size(); ++i) {
      if (const std::string inner = difference(sent[i], given[i]); !inner.empty()) {
        return "[" + std::to_string(i) + "]" + inner;
      }
    }
    return "";
  }
  if (!sent.is_object() || !given.is_object()) {
    return sent == given ? "" : ": sent " + sent.dump() + ", given " + given.dump();
  }
  for (const auto& [field, value] : sent.items()) {
    // The types have no null: a draw is a game that is over without a winner.
    const json here = given.value(field, json());
    if (const std::string inner = difference(value, here); !inner.empty() && !is_unknown(field)) {
      return "." + field + inner;
    }
  }
  for (const auto& [field, value] : given.items()) {
    if (!sent.contains(field)) {
      return "." + field + " was not sent";
    }
  }
  return "";
}
