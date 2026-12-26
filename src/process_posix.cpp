#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <csignal>
#include <filesystem>
#include <mutex>
#include <system_error>
#include <utility>

#include "process.hpp"

#ifdef __APPLE__
#include <crt_externs.h>
#define environ (*_NSGetEnviron())
#else
extern char** environ;
#endif

namespace ugi::detail {
namespace {

[[noreturn]] void fail(int error, const std::string& what) {
  throw std::system_error(error, std::generic_category(), "ugi: " + what);
}

class File {
 public:
  File() = default;
  explicit File(int descriptor) : descriptor_(descriptor) {}
  File(File&& other) noexcept : descriptor_(std::exchange(other.descriptor_, -1)) {}
  File& operator=(File&& other) noexcept {
    std::swap(descriptor_, other.descriptor_);
    return *this;
  }
  File(const File&) = delete;
  File& operator=(const File&) = delete;
  ~File() { close(); }

  int get() const { return descriptor_; }

  void close() {
    if (descriptor_ >= 0) {
      ::close(std::exchange(descriptor_, -1));
    }
  }

 private:
  int descriptor_ = -1;
};

struct Pipe {
  File out;  // To read from.
  File in;   // To write to.
};

// Neither end is inherited by any program, and both are above the standard ones, which the engine
// gets as copies.
Pipe make_pipe() {
  std::array<int, 2> ends{};
#ifdef __APPLE__
  const int made = ::pipe(ends.data());
#else
  const int made = ::pipe2(ends.data(), O_CLOEXEC);
#endif
  if (made != 0) {
    fail(errno, "cannot open a pipe");
  }
  Pipe pipe{File(ends[0]), File(ends[1])};
  for (File* end : {&pipe.out, &pipe.in}) {
    if (end->get() <= STDERR_FILENO) {
      *end = File(::fcntl(end->get(), F_DUPFD_CLOEXEC, STDERR_FILENO + 1));
    }
    if (end->get() < 0 || ::fcntl(end->get(), F_SETFD, FD_CLOEXEC) != 0) {
      fail(errno, "cannot open a pipe");
    }
  }
  return pipe;
}

// This library's own end must not block, as it also waits to be cancelled.
void prepare(const File& file) {
  if (::fcntl(file.get(), F_SETFL, O_NONBLOCK) != 0) {
    fail(errno, "cannot open a pipe");
  }
#ifdef F_SETNOSIGPIPE
  // There the signal goes to the whole process, and to block it in one thread is not enough.
  if (::fcntl(file.get(), F_SETNOSIGPIPE, 1) != 0) {
    fail(errno, "cannot open a pipe");
  }
#endif
}

// Without pipe2, another thread may start a program before a pipe is marked as not to be inherited.
// Where that is so, there is this flag, by which at least an engine inherits nothing.
#ifdef POSIX_SPAWN_CLOEXEC_DEFAULT
constexpr short kSpawnFlags = POSIX_SPAWN_CLOEXEC_DEFAULT;
#else
constexpr short kSpawnFlags = 0;
#endif

// What a program gets besides its arguments.
class SpawnPlan {
 public:
  SpawnPlan() {
    check(::posix_spawn_file_actions_init(&actions_));
    check(::posix_spawnattr_init(&attributes_));
    check(::posix_spawnattr_setflags(&attributes_, kSpawnFlags));
  }
  SpawnPlan(const SpawnPlan&) = delete;
  SpawnPlan& operator=(const SpawnPlan&) = delete;
  ~SpawnPlan() {
    ::posix_spawnattr_destroy(&attributes_);
    ::posix_spawn_file_actions_destroy(&actions_);
  }

  void give(const File& file, int as) {
    check(::posix_spawn_file_actions_adddup2(&actions_, file.get(), as));
  }
  void change_directory(const std::string& directory) {
    check(::posix_spawn_file_actions_addchdir_np(&actions_, directory.c_str()));
  }
  const posix_spawn_file_actions_t* actions() const { return &actions_; }
  const posix_spawnattr_t* attributes() const { return &attributes_; }

 private:
  static void check(int error) {
    if (error != 0) {
      fail(error, "cannot prepare a program");
    }
  }

  posix_spawn_file_actions_t actions_{};
  posix_spawnattr_t attributes_{};
};

// The ends of the texts are where C expects them.
std::vector<char*> pointers_to(std::vector<std::string>& texts) {
  std::vector<char*> pointers;
  pointers.reserve(texts.size() + 1);
  for (std::string& text : texts) {
    pointers.push_back(text.data());
  }
  pointers.push_back(nullptr);
  return pointers;
}

std::vector<std::string> environment_with(const Environment& changes) {
  std::vector<std::string> all;
  for (char* const* entry = environ; entry != nullptr && *entry != nullptr; ++entry) {
    const std::string text = *entry;
    if (!changes.contains(text.substr(0, text.find('=')))) {
      all.push_back(text);
    }
  }
  for (const auto& [name, value] : changes) {
    if (value) {
      all.push_back(name + "=" + *value);
    }
  }
  return all;
}

pid_t spawn(const std::string& command, const std::vector<std::string>& args,
            const StartOptions& options, SpawnPlan& plan) {
  std::string program = command;
  if (!options.directory.empty()) {
    plan.change_directory(options.directory);
    // A path is that of this program, not one inside the new folder.
    if (program.find('/') != std::string::npos) {
      program = std::filesystem::absolute(program).string();
    }
  }
  std::vector<std::string> words{command};
  words.insert(words.end(), args.begin(), args.end());
  std::vector<std::string> environment = environment_with(options.environment);

  pid_t pid = -1;
  const int error = ::posix_spawnp(&pid, program.c_str(), plan.actions(), plan.attributes(),
                                   pointers_to(words).data(), pointers_to(environment).data());
  if (error != 0) {
    fail(error,
         "cannot start " + command + (options.directory.empty() ? "" : " in " + options.directory));
  }
  return pid;
}

class PosixProcess final : public Process {
 public:
  PosixProcess(const std::string& command, const std::vector<std::string>& args,
               const StartOptions& options) {
    Pipe input = make_pipe();
    Pipe output = make_pipe();
    Pipe errors = make_pipe();
    prepare(input.in);
    prepare(output.out);
    prepare(errors.out);

    SpawnPlan plan;
    plan.give(input.out, STDIN_FILENO);
    plan.give(output.in, STDOUT_FILENO);
    plan.give(errors.in, STDERR_FILENO);
    pid_ = spawn(command, args, options, plan);

    stdin_ = std::move(input.in);
    stdout_ = std::move(output.out);
    stderr_ = std::move(errors.out);
  }

  PosixProcess(const PosixProcess&) = delete;
  PosixProcess& operator=(const PosixProcess&) = delete;
  ~PosixProcess() override {
    if (pid_ > 0) {
      PosixProcess::kill();
      PosixProcess::wait_for_end();
    }
  }

  std::size_t read(std::span<char> buffer) override { return read_from(stdout_, buffer); }
  std::size_t read_stderr(std::span<char> buffer) override { return read_from(stderr_, buffer); }

  bool write(std::string_view bytes) override {
    while (!bytes.empty()) {
      if (!wait_for(stdin_, POLLOUT)) {
        return false;
      }
      const ssize_t written = ::write(stdin_.get(), bytes.data(), bytes.size());
      if (written >= 0) {
        bytes.remove_prefix(static_cast<std::size_t>(written));
      } else if (!try_again()) {
        return false;
      }
    }
    return true;
  }

  void close_input() override { stdin_.close(); }
  void cancel() override { cancelled_.in.close(); }

  void wait_for_end() override {
    // This leaves the process where it is: its id cannot become that of another one before the lock
    // is held, without which kill() does not use it.
    siginfo_t info{};
    while (::waitid(P_PID, static_cast<id_t>(pid_), &info, WEXITED | WNOWAIT) != 0 &&
           errno == EINTR) {
    }
    const std::scoped_lock lock(mutex_);
    int status = 0;
    pid_t collected = -1;
    do {
      collected = ::waitpid(pid_, &status, 0);
    } while (collected < 0 && errno == EINTR);
    if (collected == pid_) {  // If not, somebody else in this program has collected it.
      exit_code_ = code_of(status);
    }
    pid_ = -1;
  }

  void kill() override {
    const std::scoped_lock lock(mutex_);
    if (pid_ > 0) {
      killed_ = true;
      ::kill(pid_, SIGKILL);
    }
  }

  ExitCode exit_code() const override { return exit_code_; }

 private:
  static bool try_again() { return errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK; }

  std::size_t read_from(const File& file, std::span<char> buffer) {
    while (wait_for(file, POLLIN)) {
      const ssize_t length = ::read(file.get(), buffer.data(), buffer.size());
      if (length >= 0) {
        return static_cast<std::size_t>(length);
      }
      if (!try_again()) {
        return 0;
      }
    }
    return 0;
  }

  // False once cancelled: the end of that pipe is what wakes everybody.
  bool wait_for(const File& file, short events) {
    std::array<pollfd, 2> files{pollfd{.fd = file.get(), .events = events, .revents = 0},
                                pollfd{.fd = cancelled_.out.get(), .events = POLLIN, .revents = 0}};
    while (::poll(files.data(), files.size(), -1) < 0) {
      if (!try_again()) {
        return false;
      }
    }
    return files[1].revents == 0;
  }

  // An end that is our own doing says nothing about the engine.
  ExitCode code_of(int status) const {
    if (!WIFSIGNALED(status)) {
      return WEXITSTATUS(status);
    }
    const int signal = WTERMSIG(status);
    return killed_ && signal == SIGKILL ? ExitCode() : 128 + signal;
  }

  std::mutex mutex_;  // For what follows, while the program runs.
  pid_t pid_ = -1;
  bool killed_ = false;
  ExitCode exit_code_;

  File stdin_;
  File stdout_;
  File stderr_;
  Pipe cancelled_ = make_pipe();
};

}  // namespace

std::unique_ptr<Process> start_process(const std::string& command,
                                       const std::vector<std::string>& args,
                                       const StartOptions& options) {
  return std::make_unique<PosixProcess>(command, args, options);
}

struct SignalsBlocked::State {
  sigset_t before{};
};

// A write to an engine that is gone raises SIGPIPE in the thread that writes.
SignalsBlocked::SignalsBlocked() : state_(std::make_unique<State>()) {
  sigset_t all;
  sigfillset(&all);  // A macro on some systems.
  ::pthread_sigmask(SIG_SETMASK, &all, &state_->before);
}

SignalsBlocked::~SignalsBlocked() {
  ::pthread_sigmask(SIG_SETMASK, &state_->before, nullptr);
}

}  // namespace ugi::detail
