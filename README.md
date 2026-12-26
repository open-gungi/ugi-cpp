# ugi-client

A C++20 library that lets a program use any engine that speaks the [Universal Gungi Interface](https://github.com/open-gungi/ugi) (UGI): start it, ask it for moves, stop it. The library does not know the rules of Gungi. There are others for [TypeScript](https://github.com/open-gungi/ugi-ts), [Python](https://github.com/open-gungi/ugi-py) and [Rust](https://github.com/open-gungi/ugi-rs).

**This is a 0.1 draft.** It speaks version 0.1 of the protocol, which is itself a draft; both may still change. The protocol is in [spec/ugi.md](spec/ugi.md), and what a client library does in [spec/client/client.md](spec/client/client.md).

## Adding it

It needs a compiler with C++20 (tested: GCC 13 to 15, Clang 18 and 21), CMake 3.24 and, to be built, [nlohmann_json](https://github.com/nlohmann/json) 3.11 or later. Its headers do not need that one.

As a part of your own build:

```cmake
include(FetchContent)
set(UGI_CLIENT_FETCH_DEPENDENCIES ON)  # Leave this out if nlohmann_json is installed.
FetchContent_Declare(ugi-client
  GIT_REPOSITORY https://github.com/open-gungi/ugi-cpp.git
  GIT_TAG main)  # Better the hash of a commit.
FetchContent_MakeAvailable(ugi-client)
target_link_libraries(your_program PRIVATE ugi::client)
```

`add_subdirectory` with a copy does as well. As an installed package:

```sh
cmake -S . -B build -DUGI_CLIENT_BUILD_TESTS=OFF
cmake --build build
cmake --install build --prefix <where>
```

```cmake
find_package(ugi-client 0.1 REQUIRED)
target_link_libraries(your_program PRIVATE ugi::client)
```

With nix, the default package of `github:open-gungi/ugi-cpp` is that installed package. The code of nlohmann_json is compiled into the library, so its licence is installed beside that of the library.

## An example

```cpp
// Asks an engine for a move: best_move <engine> [arguments...]

#include <chrono>
#include <iostream>
#include <ugi/client.hpp>

int main(int argc, char** argv) {
  using std::chrono::seconds;
  if (argc < 2) {
    std::cerr << "usage: best_move <engine> [arguments...]\n";
    return 2;
  }
  try {
    const ugi::Session session = ugi::start(argv[1], {argv + 2, argv + argc}).wait_for(seconds(30));
    std::cout << "playing " << session.info().engine.name << '\n';

    const ugi::Search search = session.search({
        .rules = {.format = ugi::Format::advanced, .ruleset = "ligungi-0.26"},
        .position = {.moves = {"M*e1", "M*e9"}},
        .limits = {.time_ms = 1000},
    });
    while (const auto progress = search.next_progress()) {
      if (progress->stats && progress->stats->nodes) {
        std::cout << *progress->stats->nodes << " nodes\n";
      }
    }
    std::cout << "best move: " << search.wait().move << '\n';
  } catch (const ugi::EngineError& error) {
    std::cerr << "the engine refused: " << error.what() << '\n';
    return 1;
  } catch (const std::exception& error) {
    // ugi::SessionError if the session or a call failed, std::system_error if there is no engine.
    std::cerr << error.what() << '\n';
    return 1;
  }
}
```

## How it works

[ugi/client.hpp](include/ugi/client.hpp) has the session, [ugi/notation.hpp](include/ugi/notation.hpp) turns the text of moves and boards into values and back, and [ugi/types.hpp](generated/public/ugi/types.hpp) has the params, results and errors of the protocol.

- **Nothing waits but what says so.** `start`, `connect` and every method of a session send and return at once. What they return is waited for: `wait()`, or `wait_for(limit)`, after which the call has failed.
- **A time limit counts from the call of `wait_for`**, not from when the request was sent. So a search has none while the program loops over its progress: give `next_progress` a limit there.
- **Failures are exceptions.** `ugi::EngineError` if the engine answered with an error; the session goes on. `ugi::SessionError` if there was no answer, with `why()`: `broken`, `ended`, `closed`, `timeout` or `too_long`. Besides, a method throws `std::invalid_argument` for params that the protocol does not allow, and `start` throws `std::system_error` if there is no such program.
- **Progress** waits in the search until it is taken with `next_progress()`. If the program is slow, the oldest is dropped once 64 messages or 16 MiB wait.
- **Nothing is left behind.** A search that the program lets go of, by the end of its scope or by an exception, is stopped. A session that goes away ends its engine: it says `quit`, closes the engine's input, and kills it after two seconds. The destructor waits for that. A handshake that is given up, or whose time limit has passed, does not wait: the engine has its two seconds all the same, and the end of the program waits for them. What the engine itself has started is its own affair.
- **The end of an engine** is the end of its process, whoever holds its pipes. `close()` and `ugi::SessionError` tell its exit code: 128 + n if signal n ended it, and none if the library had to kill it.
- **`ugi::StartOptions`** has the folder and the environment of the engine, and a function that gets what it writes to its standard error. An exception from that function is dropped, and the function gets the next piece all the same.
- **Threads.** Sessions, searches and calls may be used from several threads at once. A session has three threads of its own, and two more for an engine that it has started.
- An engine that is no program can be reached with `connect` and your own `ugi::Stream`.

## Tests

```sh
cmake --preset dev && cmake --build --preset dev && ctest --preset dev
```

They need [doctest](https://github.com/doctest/doctest). With `-DUGI_CLIENT_FETCH_DEPENDENCIES=ON`, CMake downloads what is not installed.

| Test | What it shows |
|---|---|
| `library` | The shared scenarios and vectors of `spec/client`, against an engine in memory; the tests P1 to P20 of `spec/client/client.md`, against the program `tests/engine.cpp`; and what is particular to this library. |
| `example`, `example-in-readme` | The example above runs, and is the one that you read. |
| `consumer-package`, `consumer-subdirectory` | A small project uses the library in both ways. |
| `build-type`, `exports` | Who names no build type gets an optimised library. A shared one shows nothing of nlohmann_json; that is looked at on Linux, with `-DBUILD_SHARED_LIBS=ON`. |
| `spec-unchanged` | `spec/` is as it came. |
| `generated-types` | `generated/` is what the generator makes today. Left out if the generator is not installed. |

`nix flake check` runs them with GCC and with Clang and libc++, on Linux as a shared library too, and with the address, undefined-behaviour and thread sanitizers, and checks the format, clang-tidy, and that the library compiles for Windows.

### What has been tested where

- With every push, [the workflow](https://github.com/open-gungi/ugi-cpp/actions) runs the tests on Ubuntu 24.04 (GCC 13 and 14, Clang 18), macOS 15 (the Clang of Xcode) and Windows Server 2025 (MSVC), and `nix flake check` on the first two.
- The build for Windows by MinGW-w64 (GCC 15) is compiled by `nix flake check`. Its test `library`, with real child processes, passes under Wine 11, by hand.
- Linux on ARM: the flake evaluates, no more.

## Working on it

`nix develop` has all the tools. The preset `dev` makes warnings errors; a user's build never does.

- `src/connection.cpp` is the session: the threads that read and write, and the one that ends the engine. `src/messages.cpp` has the messages and all checks of values, `src/process_*.cpp` one file for each kind of system.
- `generated/` is made by `nix run .#generate`, or by `tools/generate.sh` with jq, quicktype 23 and clang-format. The output of quicktype as it comes is not fit for a public header, so `tools/schema_for_quicktype.jq` first gives the schema the order of its fields and some names, and the script afterwards gives every member a value from the start and puts the JSON code into a header of its own, which is not installed.
- The checks of clang-tidy are in `.clang-tidy`: `bugprone`, `concurrency`, `modernize`, `performance`, `misc-const-correctness`, `misc-unused` and naming, without the few rules that are named there.
- `spec/` is a copy. It is never edited here.

## Licence

[MIT](LICENSE). The library contains nlohmann_json, which has [the same licence](licenses/nlohmann_json.txt).
