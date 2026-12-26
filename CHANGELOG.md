# Changelog

## 0.1.0 (unreleased)

The first version: a client for version 0.1 (draft) of the protocol.

- Starts an engine as a program, or talks to one over a stream that the caller has opened.
- `ping`, `set_options`, `legal_moves`, `search` with its progress, `stop` and `ponder_hit`, and `close`.
- `close()` gives the exit code of the engine, or nothing if the engine had to be killed.
- Moves and boards from text and to text.

### Since it became public

- An engine has ended when its process has, also if a program that it started still holds its pipes.
  Before, no call failed until that program had ended too.
- After the end of a session every call fails with its error, also one whose params do not fit or
  that would be too long to send.
- A byte order mark before a message ends the session, and so does a NUL behind it. Before, what
  stood behind the NUL was lost without a word.
- The progress that waits for the program is limited to 16 MiB too.
- `StartOptions` has the folder of the engine (`directory`) and changes to its environment
  (`environment`).
- An exception from `on_stderr` is dropped, and the reading goes on. Before, it ended the program.
- A handshake whose time limit passes fails at once. The engine still gets two seconds to end by
  itself, for which only the end of the program waits. The same goes for an `Opening` that is
  dropped.
- A board whose ranks do not have nine squares is sent, for the engine to refuse. `parse_board` still
  takes it for no board.
- The licences of this library and of nlohmann_json, which is compiled into it, are installed.
- A build without a build type is optimised. A shared library shows no names of nlohmann_json.
