#include <ugi/client.hpp>
#include <ugi/notation.hpp>

int main(int argc, char** argv) {
  if (argc != 2 || !ugi::parse_move("P*e3")) {
    return 1;
  }
  const ugi::Session session = ugi::start(argv[1]).wait();
  session.ping().wait();
  return session.close().wait().value_or(1);
}
