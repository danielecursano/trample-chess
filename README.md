# Trample chess

A chess variant you can play in the browser, against the computer or with a
second person on the same board. Bishops, rooks and queens can slide through
one of their own pieces, at the cost of losing it.

## Play

Open `trample-chess.html` in a browser. There is nothing to install.

## Rules

Everything not listed here works as in normal chess.

- A bishop, rook or queen can slide through one of its own pieces, or stop on
  it. That piece is removed. The same slide can end by capturing an enemy.
- A knight can land on one of its own pieces and remove it.
- At most one of your own pieces is removed per move, and never the king.
- Kings and pawns never trample. Enemy pieces still block.
- A piece never gives check through its own side.
- Tramples can be unlimited, 3 each or 1 each per game.

To stop on your own piece, drag onto it, or hold Shift and click.

## Files

| File | Purpose |
| --- | --- |
| `trample-chess.html` | The whole game: rules, computer opponent and interface |
| `trample_engine.cpp` | Second implementation of the rules, used to check the game |
| `verify.js` | Plays random games with the game's rules and writes out the positions |

## Check the rules

You need a C++17 compiler, `make` and Node.js.

```sh
make          # build the C++ engine
make verify   # compare both implementations on 1000 random games
make perft    # with trampling off, match the known count for normal chess
```

Choose other games with `make verify GAMES=5000 SEED=7`.

If you change a rule, change it in both `trample-chess.html` and
`trample_engine.cpp`, then run `make verify`.
