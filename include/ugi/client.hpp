// A client for engines that speak the Universal Gungi Interface.

#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <ugi/types.hpp>
#include <utility>
#include <vector>

namespace ugi::detail {
class Connection;
class Request;
}  // namespace ugi::detail

// Visible outside of a shared library.
#if defined(__GNUC__) && !defined(_WIN32)
#pragma GCC visibility push(default)
#endif

namespace ugi {

class Stream;
struct StartOptions;

/// The exit code of an engine: 128 + n if signal n ended it. Empty if it is not known, if the
/// library had to kill the engine, or if it did not start it.
using ExitCode = std::optional<int>;

/// The engine answered with an error. Only that call has failed; the session goes on.
class EngineError : public std::runtime_error {
 public:
  explicit EngineError(Error error);

  [[nodiscard]] const Error& error() const noexcept { return error_; }
  [[nodiscard]] ErrorKind kind() const noexcept { return error_.data.kind; }

 private:
  Error error_;
};

/// Why a call failed without an answer from the engine.
enum class Failure {
  broken,    ///< The engine sent what the protocol does not allow. The session is over.
  ended,     ///< The engine ended by itself. The session is over.
  closed,    ///< The program closed the session.
  timeout,   ///< The time limit of this call passed. The session goes on.
  too_long,  ///< The request would be longer than 1 MiB and was not sent. The session goes on.
};

class SessionError : public std::runtime_error {
 public:
  SessionError(Failure why, const std::string& message, ExitCode exit_code = {});

  [[nodiscard]] Failure why() const noexcept { return why_; }
  /// Known for Failure::ended alone.
  [[nodiscard]] ExitCode exit_code() const noexcept { return exit_code_; }

 private:
  Failure why_;
  ExitCode exit_code_;
};

/// The answer to a request that has been sent. T is void where the answer says nothing.
/// It may be asked from several threads, and more than once.
template <class T>
class Call {
 public:
  /// Waits for the answer. Throws EngineError or SessionError if the call failed.
  T wait() const;

  /// The same, but once the limit has passed the call has failed, with Failure::timeout. The limit
  /// counts from this call, not from when the request was sent.
  T wait_for(std::chrono::milliseconds limit) const;

  /// Whether wait() would return or throw at once.
  [[nodiscard]] bool done() const;

 private:
  friend class Search;
  friend class Session;
  explicit Call(std::shared_ptr<detail::Request> request) : request_(std::move(request)) {}

  std::shared_ptr<detail::Request> request_;
};

extern template class Call<void>;
extern template class Call<LegalMovesResult>;
extern template class Call<StopResult>;
extern template class Call<ExitCode>;

/// A search that has been sent. It may be used from several threads at the same time.
/// If it goes away before the search has ended, the engine is told to stop it.
class [[nodiscard]] Search {
 public:
  Search(Search&&) noexcept = default;
  Search& operator=(Search&& other) noexcept;
  Search(const Search&) = delete;
  Search& operator=(const Search&) = delete;
  ~Search();

  /// Waits for the result. Throws EngineError or SessionError if the search failed.
  SearchResult wait() const;

  /// The same, but once the limit has passed the search has failed, with Failure::timeout, and the
  /// engine is told to stop it. The limit counts from this call, not from when the search was sent.
  SearchResult wait_for(std::chrono::milliseconds limit) const;

  /// Whether wait() would return or throw at once.
  [[nodiscard]] bool done() const;

  /// Takes the oldest progress not taken yet, and waits for it if need be. Empty once the search is
  /// over and everything has been taken. No more than 64 wait, and no more than 16 MiB of messages:
  /// the oldest are dropped for a new one.
  std::optional<Progress> next_progress() const;

  /// The same, but also empty once the limit has passed. With a limit of 0 it does not wait.
  std::optional<Progress> next_progress(std::chrono::milliseconds limit) const;

  /// Ends the search: wait() then gives the best move so far or, with `discard`, throws the error
  /// `cancelled` of the engine. May be called at any time.
  Call<StopResult> stop(bool discard = false) const;

  /// After a search with `ponder`: the expected move was played. Takes the new clocks if the limits
  /// of the search had clocks.
  Call<void> ponder_hit(std::optional<Clock> clock = std::nullopt) const;

 private:
  friend class Session;
  Search(std::shared_ptr<detail::Connection> connection, std::shared_ptr<detail::Request> request);
  void give_up() noexcept;

  std::shared_ptr<detail::Connection> connection_;
  std::shared_ptr<detail::Request> request_;
};

/// A conversation with one engine. Its methods send and return without waiting, may be called from
/// several threads, and throw std::invalid_argument for params that the protocol does not allow.
///
/// The destructor ends the engine as close() does, and waits for that.
class Session {
 public:
  Session(Session&&) noexcept = default;
  Session& operator=(Session&& other) noexcept;
  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;
  ~Session();

  /// What the engine said about itself.
  [[nodiscard]] const InitializeResult& info() const noexcept { return info_; }

  [[nodiscard]] Call<void> ping() const;
  [[nodiscard]] Call<void> set_options(std::map<std::string, OptionValue> options) const;
  [[nodiscard]] Call<LegalMovesResult> legal_moves(Rules rules, Position position) const;
  [[nodiscard]] Search search(const SearchParams& params) const;

  /// Tells the engine to end, and kills it if it has not done so after two seconds. Calls that are
  /// still open fail. The answer is the exit code of the engine.
  Call<ExitCode> close() const;

 private:
  friend class Opening;
  Session(std::shared_ptr<detail::Connection> connection, InitializeResult info);
  void end() noexcept;

  std::shared_ptr<detail::Connection> connection_;
  InitializeResult info_;
};

/// A session whose engine has not introduced itself yet. If it goes away, so does the engine: that
/// takes up to two seconds, for which nobody waits but the end of the program.
class [[nodiscard]] Opening {
 public:
  Opening(Opening&&) noexcept = default;
  Opening& operator=(Opening&& other) noexcept;
  Opening(const Opening&) = delete;
  Opening& operator=(const Opening&) = delete;
  ~Opening();

  /// Waits for the engine and gives the session, once. Throws EngineError if the engine speaks no
  /// version that the library speaks, and SessionError if there is no session for another reason.
  Session wait();

  /// The same, but once the limit has passed the opening has failed, with Failure::timeout. The
  /// limit counts from this call.
  Session wait_for(std::chrono::milliseconds limit);

  /// Whether wait() would return or throw at once.
  [[nodiscard]] bool done() const;

 private:
  friend Opening start(const std::string&, const std::vector<std::string>&, const StartOptions&);
  friend Opening connect(std::unique_ptr<Stream>, const ClientInfo&);
  explicit Opening(std::shared_ptr<detail::Connection> connection);
  void end() noexcept;

  std::shared_ptr<detail::Connection> connection_;
};

/// Variables by their names. One without a value is to be taken away.
using Environment = std::map<std::string, std::optional<std::string>>;

struct StartOptions {
  /// How the program introduces itself to the engine.
  ClientInfo client{.name = "ugi-client"};

  /// Gets what the engine writes to its standard error, piece by piece, on a thread of the library.
  /// It should return soon, and must not end the session. An exception that it throws is dropped,
  /// and it still gets the next piece. It is not called any more once the Opening or the Session
  /// has gone.
  std::function<void(std::string_view)> on_stderr{};

  /// The folder in which the engine runs. If it is empty, that is the one of the program.
  std::string directory{};

  /// What is different in the environment of the engine. All else is as in that of the program.
  Environment environment{};
};

/// Starts an engine, never through a shell, and introduces the program to it. All texts are UTF-8.
///
/// A command without a folder is looked up in the PATH of the program, on Windows also where
/// CreateProcess looks. One with a relative path starts from the folder of the program, not from
/// that of the options. On Windows batch files are refused, as a shell would run them.
///
/// Throws std::system_error, which names the command, if it cannot be started.
Opening start(const std::string& command, const std::vector<std::string>& args = {},
              const StartOptions& options = {});

/// A connection to an engine that runs already, for connect(). The library reads on one thread and
/// writes on another. An exception from read() or write() counts as the end of the stream; the
/// others must not throw.
class Stream {
 public:
  Stream() = default;
  Stream(const Stream&) = delete;
  Stream& operator=(const Stream&) = delete;
  virtual ~Stream() = default;

  /// Waits for something to read, puts it into the buffer and returns its length; 0 at the end. A
  /// session that closes waits for that end, but no longer than two seconds.
  virtual std::size_t read(std::span<char> buffer) = 0;

  /// Writes all of it, waiting if need be. False if the engine takes no more.
  virtual bool write(std::string_view bytes) = 0;

  /// Tells the engine that nothing more will be written. Called on the thread that writes.
  virtual void close_input() = 0;

  /// Makes read() and write() return at once, now and from now on. Called on a third thread.
  virtual void cancel() = 0;
};

/// Does what start() does over a stream that somebody else has opened. The library may use the
/// stream for two seconds more after an Opening has gone, and not at all after a Session has.
Opening connect(std::unique_ptr<Stream> stream, const ClientInfo& client = StartOptions().client);

}  // namespace ugi

#if defined(__GNUC__) && !defined(_WIN32)
#pragma GCC visibility pop
#endif
