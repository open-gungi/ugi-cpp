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
