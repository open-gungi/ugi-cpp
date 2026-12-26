// A program that gives up the handshake with an engine and then ends itself: leaver <engine>
// It prints what the engine writes to its standard error, which is its process id.

#include <chrono>
#include <iostream>
#include <string_view>
#include <ugi/client.hpp>

int main(int /*argc*/, char** argv) {
  const auto print = [](std::string_view text) { std::cout << text << std::flush; };
  try {
    ugi::start(argv[1], {"never answering"}, {.on_stderr = print})
        .wait_for(std::chrono::milliseconds(300));
  } catch (const ugi::SessionError& error) {
    return error.why() == ugi::Failure::timeout ? 0 : 1;
  }
  return 1;
}
