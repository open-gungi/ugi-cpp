# Changelog

## 0.1.0 (unreleased)

The first version: a client for version 0.1 (draft) of the protocol.

- Starts an engine as a program, or talks to one over a stream that the caller has opened.
- `ping`, `set_options`, `legal_moves`, `search` with its progress, `stop` and `ponder_hit`, and `close`.
- `close()` gives the exit code of the engine, or nothing if the engine had to be killed. Before, it gave 137 then, or 1 on Windows.
- Moves and boards from text and to text.
