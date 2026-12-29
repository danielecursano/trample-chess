# Trample chess

A chess variant with its own engine. Bishops, rooks and queens can slide
through their own pieces, at the cost of losing them. Play it in the browser
against the engine, or watch the engine think and play itself. Everything runs
on your computer.

## Run it

You need a C++17 compiler, `make` and [Node.js](https://nodejs.org) 18 or later.

```sh
make run
```

Then open <http://localhost:8080>. For another port, use `make run PORT=9000`.
Ctrl+C stops the server.

- **Play the engine** at three strengths, as White or Black.
- **Watch the engine** play against itself, and pause it whenever you like.
- **Engine analysis** shows the score, the search depth and the engine's best
  lines for the position on the board. Step back through the moves to analyse
  earlier positions. Scores are in pawns, and + is good for White.
- **Two players** can share the board.
- **Sounds** mark moves, captures, checks and checkmate. You can turn them off.

## Rules

Everything not listed here works as in normal chess.

- A bishop, rook or queen can slide through its own pieces, or stop on one.
  Those pieces are removed. The same slide can end by capturing an enemy.
- A knight can land on one of its own pieces and remove it.
- Kings and pawns never trample, and your own king can't be trampled. Enemy
  pieces still block.
- A piece never gives check through its own side.

Two settings change how much you can trample:

| Setting | Options |
| --- | --- |
| Pieces per move | **One**, or **No limit**: a slide can remove every own piece in its way |
| Pieces per game | **Unlimited**, 3 each or 1 each |

To stop on your own piece, drag onto it, or hold Shift and click.

## How it fits together

```
client/  the page  --HTTP-->  server/  --text commands-->  engine/  the C++ engine
```

| Path | Purpose |
| --- | --- |
| `engine/engine.hpp` | Rules, evaluation and search |
| `engine/main.cpp` | Text interface to the engine, in the style of UCI |
| `server/server.js` | Local server, with no packages to install. Accepts connections from this computer only |
| `client/` | The page. `rules.js` holds the rules, `app.js` the interface |
| `tests/` | A second C++ version of the rules, and the tests |
| `analysis/` | [What thousands of engine games say about the variant](analysis/README.md) |

You can also talk to the engine directly:

```sh
make
./trample
setoption name Rule value nolimit
position startpos moves e2e4 e7e5
go movetime 2000 multipv 3
```

## Tests

```sh
make test
```

This plays random games with the page's rules and checks every position against
the engine and against a separate C++ version of the rules. It also matches the
known move count for normal chess, and tests the server.

If you change a rule, change it in `client/rules.js`, `engine/engine.hpp` and
`tests/reference.cpp`, then run `make test`.
