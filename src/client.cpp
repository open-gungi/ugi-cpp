#include <algorithm>
#include <types_json.hpp>
#include <ugi/client.hpp>
#include <utility>

#include "connection.hpp"
#include "process.hpp"
#include "request.hpp"

namespace ugi {
namespace {

using detail::Connection;
using detail::End;
using detail::Method;
using detail::Request;

End timed_out() {
  return {Failure::timeout, "the time limit passed"};
}

}  // namespace

EngineError::EngineError(Error error)
    : std::runtime_error(json(error.data.kind).get<std::string>() + ": " + error.message),
      error_(std::move(error)) {}

SessionError::SessionError(Failure why, const std::string& message, ExitCode exit_code)
    : std::runtime_error(message), why_(why), exit_code_(exit_code) {}

template <class T>
T Call<T>::wait() const {
  const detail::Result& result = request_->result();
  if constexpr (!std::is_void_v<T>) {
    return std::get<T>(result);
  }
}

template <class T>
T Call<T>::wait_for(std::chrono::milliseconds limit) const {
  if (!request_->wait(limit)) {
    request_->finish(timed_out());
  }
  return wait();
}

template <class T>
bool Call<T>::done() const {
  return request_->done();
}

template class Call<void>;
template class Call<LegalMovesResult>;
template class Call<StopResult>;
template class Call<ExitCode>;

Search::Search(std::shared_ptr<Connection> connection, std::shared_ptr<Request> request)
    : connection_(std::move(connection)), request_(std::move(request)) {}

Search& Search::operator=(Search&& other) noexcept {
  if (this != &other) {
    give_up();
    connection_ = std::move(other.connection_);
    request_ = std::move(other.request_);
  }
  return *this;
}

Search::~Search() {
  give_up();
}

void Search::give_up() noexcept {
  if (connection_) {
    connection_->give_up(*request_, End{Failure::closed, "the search was given up"});
  }
}

SearchResult Search::wait() const {
  return std::get<SearchResult>(request_->result());
}

SearchResult Search::wait_for(std::chrono::milliseconds limit) const {
  if (!request_->wait(limit)) {
    connection_->give_up(*request_, timed_out());
  }
  return wait();
}

bool Search::done() const {
  return request_->done();
}

std::optional<Progress> Search::next_progress() const {
  return request_->take_progress(std::nullopt);
}

std::optional<Progress> Search::next_progress(std::chrono::milliseconds limit) const {
  return request_->take_progress(limit);
}

Call<StopResult> Search::stop(bool discard) const {
  StopParams params{.search = request_->id()};
  if (discard) {
    params.discard = true;
  }
  return Call<StopResult>(connection_->send(Method::stop, params));
}

Call<void> Search::ponder_hit(std::optional<Clock> clock) const {
  return Call<void>(connection_->send(Method::ponder_hit,
                                      PonderHitParams{.search = request_->id(), .clock = clock}));
}

Session::Session(std::shared_ptr<Connection> connection, InitializeResult info)
    : connection_(std::move(connection)), info_(std::move(info)) {}

Session& Session::operator=(Session&& other) noexcept {
  if (this != &other) {
    end();
    connection_ = std::move(other.connection_);
    info_ = std::move(other.info_);
  }
  return *this;
}

Session::~Session() {
  end();
}

void Session::end() noexcept {
  if (connection_) {
    connection_->close();
    connection_->join();
  }
}

Call<void> Session::ping() const {
  return Call<void>(connection_->send(Method::ping));
}

Call<void> Session::set_options(std::map<std::string, OptionValue> options) const {
  return Call<void>(
      connection_->send(Method::set_options, SetOptionsParams{.options = std::move(options)}));
}

Call<LegalMovesResult> Session::legal_moves(Rules rules, Position position) const {
  return Call<LegalMovesResult>(connection_->send(
      Method::legal_moves,
      LegalMovesParams{.rules = std::move(rules), .position = std::move(position)}));
}

Search Session::search(const SearchParams& params) const {
  return {connection_, connection_->send(Method::search, params)};
}

Call<ExitCode> Session::close() const {
  return Call<ExitCode>(connection_->close());
}

Opening::Opening(std::shared_ptr<Connection> connection) : connection_(std::move(connection)) {}

Opening& Opening::operator=(Opening&& other) noexcept {
  if (this != &other) {
    end();
    connection_ = std::move(other.connection_);
  }
  return *this;
}

Opening::~Opening() {
  end();
}

void Opening::end() noexcept {
  if (connection_) {
    Connection::let_go(std::move(connection_));
  }
}

Session Opening::wait() {
  if (!connection_) {
    throw std::logic_error("ugi: this session has been taken already");
  }
  auto info = std::get<InitializeResult>(connection_->opening()->result());
  return {std::move(connection_), std::move(info)};
}

Session Opening::wait_for(std::chrono::milliseconds limit) {
  if (connection_ && !connection_->opening()->wait(limit)) {
    connection_->give_up(*connection_->opening(), timed_out());
    connection_->close();
  }
  return wait();
}

bool Opening::done() const {
  return !connection_ || connection_->opening()->done();
}

Opening start(const std::string& command, const std::vector<std::string>& args,
              const StartOptions& options) {
  const auto require = [](bool condition, const char* problem) {
    if (!condition) {
      throw std::invalid_argument(std::string("ugi: ") + problem);
    }
  };
  const auto whole = [](const std::string& text) { return text.find('\0') == std::string::npos; };
  require(whole(command) && std::ranges::all_of(args, whole) && whole(options.directory),
          "a program cannot be given a text with a zero byte in it");
  for (const auto& [name, value] : options.environment) {
    require(!name.empty() && name.find('=') == std::string::npos && whole(name) &&
                whole(value.value_or("")),
            "a variable of the environment has a name without `=`, and no zero byte");
  }
  auto process = detail::start_process(command, args, options);
  auto* const started = process.get();
  return Opening(std::make_shared<Connection>(std::move(process), started, options));
}

Opening connect(std::unique_ptr<Stream> stream, const ClientInfo& client) {
  return Opening(
      std::make_shared<Connection>(std::move(stream), nullptr, StartOptions{.client = client}));
}

}  // namespace ugi
