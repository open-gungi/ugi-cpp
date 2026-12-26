// What several tests need.

#pragma once

#include <atomic>
#include <chrono>
#include <functional>
#include <nlohmann/json.hpp>
#include <string>
#include <thread>
#include <ugi/client.hpp>

// Ends the test program if a test stands still.
class Limit {
 public:
  explicit Limit(std::chrono::seconds limit);
  Limit(const Limit&) = delete;
  Limit& operator=(const Limit&) = delete;
  ~Limit();

 private:
  std::atomic<bool> over_ = false;
  std::thread watch_;
};

nlohmann::json read_json(const std::string& path_in_spec);

// {"result": ...}, {"error": ...} as in the protocol, or {"fails": "broken"} and the like.
nlohmann::json outcome_of(const std::function<nlohmann::json()>& wait);

// The answer of a call as JSON; {} where it says nothing.
nlohmann::json answer(const ugi::Call<void>& call);
nlohmann::json answer(const ugi::Call<ugi::LegalMovesResult>& call);
nlohmann::json answer(const ugi::Call<ugi::StopResult>& call);

// The first place where a value that the program was given differs from what the engine sent; empty
// if there is none. Fields that no type has (`later`, `x-...`) may be missing.
std::string difference(const nlohmann::json& sent, const nlohmann::json& given);
