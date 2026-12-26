#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <system_error>
#include <utility>

#include "process.hpp"

namespace ugi::detail {
namespace {

using std::chrono::steady_clock;

[[noreturn]] void fail(const std::string& what) {
  throw std::system_error(static_cast<int>(::GetLastError()), std::system_category(),
                          "ugi: " + what);
}

class Handle {
 public:
  Handle() = default;
  explicit Handle(HANDLE handle) : handle_(handle == INVALID_HANDLE_VALUE ? nullptr : handle) {}
  Handle(Handle&& other) noexcept : handle_(std::exchange(other.handle_, nullptr)) {}
  Handle& operator=(Handle&& other) noexcept {
    std::swap(handle_, other.handle_);
    return *this;
  }
  Handle(const Handle&) = delete;
  Handle& operator=(const Handle&) = delete;
  ~Handle() { close(); }

  HANDLE get() const { return handle_; }

  void close() {
    if (handle_ != nullptr) {
      ::CloseHandle(std::exchange(handle_, nullptr));
    }
  }

 private:
  HANDLE handle_ = nullptr;
};

Handle make_event() {
  Handle event(::CreateEventW(nullptr, /*bManualReset=*/TRUE, /*bInitialState=*/FALSE, nullptr));
  if (event.get() == nullptr) {
    fail("cannot make an event");
  }
  return event;
}

struct Pipe {
  Handle ours;    // Overlapped, so that waiting can be cancelled.
  Handle theirs;  // To be inherited, and plain, as programs expect.
};

// Windows has overlapped pipes only with a name.
Pipe make_pipe(DWORD our_access, DWORD their_access) {
  constexpr DWORD kBuffer = 64 * 1024;
  static std::atomic<unsigned> counter = 0;
  // The address tells several copies of this library in one process apart.
  const std::wstring name = L"\\\\.\\pipe\\ugi-client." + std::to_wstring(::GetCurrentProcessId()) +
                            L"." + std::to_wstring(reinterpret_cast<std::uintptr_t>(&counter)) +
                            L"." + std::to_wstring(counter++);
  Pipe pipe;
  pipe.ours = Handle(::CreateNamedPipeW(
      name.c_str(), our_access | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
      PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
      /*nMaxInstances=*/1, kBuffer, kBuffer, 0, nullptr));
  if (pipe.ours.get() == nullptr) {
    fail("cannot open a pipe");
  }
  SECURITY_ATTRIBUTES inherited{sizeof(SECURITY_ATTRIBUTES), nullptr, /*bInheritHandle=*/TRUE};
  pipe.theirs =
      Handle(::CreateFileW(name.c_str(), their_access, 0, &inherited, OPEN_EXISTING, 0, nullptr));
  if (pipe.theirs.get() == nullptr) {
    fail("cannot open a pipe");
  }
  return pipe;
}

std::wstring widen(const std::string& text) {
  if (text.empty()) {
    return {};
  }
  const int size = static_cast<int>(text.size());
  const int length =
      ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), size, nullptr, 0);
  if (length == 0) {
    throw std::invalid_argument("ugi: a command or an argument is no UTF-8");
  }
  std::wstring wide(static_cast<std::size_t>(length), L'\0');
  ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), size, wide.data(), length);
  return wide;
}

// The way in which programs take their command line apart: a backslash is itself, unless a quote
// comes after it or after more of them. Everything is quoted, so that no program expands a `*`.
std::wstring quote(const std::wstring& argument) {
  std::wstring quoted = L"\"";
  std::size_t backslashes = 0;
  for (const wchar_t character : argument) {
    if (character == L'"') {
      quoted.append(backslashes + 1, L'\\');
    }
    backslashes = character == L'\\' ? backslashes + 1 : 0;
    quoted += character;
  }
  quoted.append(backslashes, L'\\');
  return quoted + L'"';
}

// CreateProcessW would hand a batch file to a shell, which reads arguments in its own way.
bool needs_shell(std::string command) {
  while (command.ends_with('.') || command.ends_with(' ')) {
    command.pop_back();
  }
  std::transform(command.begin(), command.end(), command.begin(), [](unsigned char character) {
    return static_cast<char>(std::tolower(character));
  });
  return command.ends_with(".bat") || command.ends_with(".cmd");
}

// Names the only handles that a program is to inherit.
class Inheritance {
 public:
  explicit Inheritance(std::array<HANDLE, 3> handles) : handles_(handles) {
    SIZE_T size = 0;
    ::InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    storage_.resize(size);
    if (!::InitializeProcThreadAttributeList(get(), 1, 0, &size)) {
      fail("cannot prepare a program");
    }
    if (!::UpdateProcThreadAttribute(get(), 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles_.data(),
                                     sizeof(handles_), nullptr, nullptr)) {
      ::DeleteProcThreadAttributeList(get());
      fail("cannot prepare a program");
    }
  }
  Inheritance(const Inheritance&) = delete;
  Inheritance& operator=(const Inheritance&) = delete;
  ~Inheritance() { ::DeleteProcThreadAttributeList(get()); }

  LPPROC_THREAD_ATTRIBUTE_LIST get() {
    return reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage_.data());
  }

 private:
  std::array<HANDLE, 3> handles_;
  std::vector<std::byte> storage_;
};

Handle spawn(const std::string& command, const std::vector<std::string>& args, HANDLE input,
             HANDLE output, HANDLE errors) {
  if (needs_shell(command)) {
    throw std::system_error(std::make_error_code(std::errc::executable_format_error),
                            "ugi: cannot start " + command + " without a shell");
  }
  std::wstring line = L"\"" + widen(command) + L"\"";
  for (const std::string& argument : args) {
    line += L' ' + quote(widen(argument));
  }

  Inheritance inheritance({input, output, errors});
  STARTUPINFOEXW startup{};
  startup.StartupInfo.cb = sizeof(startup);
  startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
  startup.StartupInfo.hStdInput = input;
  startup.StartupInfo.hStdOutput = output;
  startup.StartupInfo.hStdError = errors;
  startup.lpAttributeList = inheritance.get();
  PROCESS_INFORMATION started{};
  if (!::CreateProcessW(nullptr, line.data(), nullptr, nullptr, /*bInheritHandles=*/TRUE,
                        EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW, nullptr, nullptr,
                        &startup.StartupInfo, &started)) {
    fail("cannot start " + command);
  }
  ::CloseHandle(started.hThread);
  return Handle(started.hProcess);
}

class WindowsProcess final : public Process {
 public:
  WindowsProcess(const std::string& command, const std::vector<std::string>& args) {
    Pipe input = make_pipe(PIPE_ACCESS_OUTBOUND, GENERIC_READ);
    Pipe output = make_pipe(PIPE_ACCESS_INBOUND, GENERIC_WRITE);
    Pipe errors = make_pipe(PIPE_ACCESS_INBOUND, GENERIC_WRITE);
    process_ = spawn(command, args, input.theirs.get(), output.theirs.get(), errors.theirs.get());
    stdin_.pipe = std::move(input.ours);
    stdout_.pipe = std::move(output.ours);
    stderr_.pipe = std::move(errors.ours);
  }

  WindowsProcess(const WindowsProcess&) = delete;
  WindowsProcess& operator=(const WindowsProcess&) = delete;
  ~WindowsProcess() override { end(steady_clock::now()); }

  std::size_t read(std::span<char> buffer) override { return read_from(stdout_, buffer); }
  std::size_t read_stderr(std::span<char> buffer) override { return read_from(stderr_, buffer); }

  bool write(std::string_view bytes) override {
    while (!bytes.empty()) {
      const auto written = transfer(stdin_, [&](OVERLAPPED* operation) {
        return ::WriteFile(stdin_.pipe.get(), bytes.data(), static_cast<DWORD>(bytes.size()),
                           nullptr, operation);
      });
      if (!written) {
        return false;
      }
      bytes.remove_prefix(*written);
    }
    return true;
  }

  void close_input() override { stdin_.pipe.close(); }
  void cancel() override { ::SetEvent(cancelled_.get()); }
  ExitCode reap(steady_clock::time_point deadline) override { return end(deadline); }

 private:
  struct Channel {
    Handle pipe;
    Handle finished = make_event();
  };

  std::size_t read_from(Channel& channel, std::span<char> buffer) {
    while (true) {
      const auto length = transfer(channel, [&](OVERLAPPED* operation) {
        return ::ReadFile(channel.pipe.get(), buffer.data(), static_cast<DWORD>(buffer.size()),
                          nullptr, operation);
      });
      if (!length) {
        return 0;
      }
      if (*length > 0) {  // An engine that writes nothing makes a read of nothing.
        return *length;
      }
    }
  }

  // Starts an operation and waits for it. Empty if the other end is gone, or once cancelled.
  template <class Start>
  std::optional<std::size_t> transfer(Channel& channel, Start start) {
    if (::WaitForSingleObject(cancelled_.get(), 0) == WAIT_OBJECT_0) {
      return std::nullopt;
    }
    OVERLAPPED operation{};
    operation.hEvent = channel.finished.get();
    if (!start(&operation) && ::GetLastError() != ERROR_IO_PENDING) {
      return std::nullopt;
    }
    const std::array<HANDLE, 2> events{channel.finished.get(), cancelled_.get()};
    if (::WaitForMultipleObjects(2, events.data(), /*bWaitAll=*/FALSE, INFINITE) != WAIT_OBJECT_0) {
      ::CancelIoEx(channel.pipe.get(), &operation);
    }
    DWORD length = 0;
    if (!::GetOverlappedResult(channel.pipe.get(), &operation, &length, /*bWait=*/TRUE)) {
      return std::nullopt;
    }
    return length;
  }

  ExitCode end(steady_clock::time_point deadline) {
    const Handle process = std::move(process_);
    if (process.get() == nullptr) {
      return std::nullopt;
    }
    const auto left =
        std::chrono::duration_cast<std::chrono::milliseconds>(deadline - steady_clock::now());
    const auto limit = static_cast<DWORD>(std::max<long long>(left.count(), 0));
    if (::WaitForSingleObject(process.get(), limit) != WAIT_OBJECT_0) {
      ::TerminateProcess(process.get(), 1);
      ::WaitForSingleObject(process.get(), INFINITE);
      return std::nullopt;  // How it ends now is our doing, and says nothing about the engine.
    }
    DWORD code = 0;
    return ::GetExitCodeProcess(process.get(), &code) ? ExitCode(static_cast<int>(code))
                                                      : std::nullopt;
  }

  Handle process_;
  Channel stdin_;
  Channel stdout_;
  Channel stderr_;
  Handle cancelled_ = make_event();
};

}  // namespace

std::unique_ptr<Process> start_process(const std::string& command,
                                       const std::vector<std::string>& args) {
  return std::make_unique<WindowsProcess>(command, args);
}

// Windows sends no signals to threads.
struct SignalsBlocked::State {};
SignalsBlocked::SignalsBlocked() = default;
SignalsBlocked::~SignalsBlocked() = default;

}  // namespace ugi::detail
