# Analysis

Is Trample chess balanced, can anyone win by force from the start, and how
should you play it? These answers come from the engine: 5,900 recorded games
against itself, plus exhaustive searches of the opening.

**In short:** no forced early win turned up, and the balance is close to normal
chess. Removing the limit of one piece per move changes little.

## Balance

The same engine plays both sides, looking at 20,000 positions per move. The
first 8 half-moves are picked at random among good moves, so the games differ.
A score of 50% means both sides do equally well. The ± is a 95% margin, in
percentage points.

| Rules | Games | White wins | Draws | Black wins | White's score |
| --- | --- | --- | --- | --- | --- |
| Normal chess | 1000 | 40.1% | 27.7% | 32.2% | 53.9% ± 2.6 |
| One piece per move | 1000 | 40.1% | 23.4% | 36.5% | 51.8% ± 2.7 |
| No limit per move | 1000 | 42.3% | 23.7% | 34.0% | 54.1% ± 2.7 |
| One per move, 3 per game | 1000 | 45.5% | 22.1% | 32.4% | 56.5% ± 2.7 |
| One per move, 1 per game | 1000 | 41.4% | 22.6% | 36.0% | 52.7% ± 2.7 |
| Only White tramples | 300 | 69.0% | 16.7% | 14.3% | 77.3% ± 4.1 |
| Only Black tramples | 300 | 12.7% | 16.3% | 71.0% | 20.8% ± 4.0 |

- With unlimited tramples per game, both rules score within the margin of
  normal chess.
- Trampling is a big advantage: a side that can do it alone scores nearly 80%.
  If you cap it, give both players the same number.
- Slower games, at 120,000 positions per move, agree but are fewer: 49.0% ± 6.6
  for normal chess and 52.7% ± 7.0 for one piece per move, 150 games each.

## Forced wins

These searches try every move, so within their depth the answer is exact.

- White can't force checkmate within 5 moves from the start, under either rule.
- None of White's first moves lets Black force checkmate within 4 moves.

## How trampling is used

| | One piece per move | No limit |
| --- | --- | --- |
| Tramples per game, both sides | 2.4 | 2.5 |
| Games with at least one | 92% | 93% |
| Typical move of the first one | 19 | 20 |
| Tramples that also captured an enemy | 64% | 66% |
| Tramples that cost only pawns | 87% | 84% |
| Made by a rook | 50% | 52% |
| Tramples that removed several pieces | – | 148 of 2,523 |

## Strategy

- **Save your tramples.** The engine rarely tramples in the opening.
- **Trample to win something.** Most of its tramples capture a piece and cost
  only a pawn.
- **Use your rooks.** They make half of all tramples.
- **Look one piece further before you capture.** An enemy queen, rook or bishop
  may reach that square through one of its own pieces.

## Openings

These use one piece per move. The engine likes the usual first moves: 1.e4,
1.d4, 1.Nf3 and 1.Nc3 are roughly equal. The pieces a move tramples are in
brackets.

Some normal lines fail, because a queen can trample its own d-pawn:

- **Scandinavian:** 1.e4 d5 2.exd5 Qxd5? loses the queen to 3.Qxd5 (−d2).
- **Scotch:** 1.e4 e5 2.Nf3 Nc6 3.d4 exd4 4.Nxd4? loses a knight to 4...Nxd4,
  because 5.Qxd4 Qxd4 (−d7) wins the queen.

Traps and oddities:

- 1.e4 Nf6 2.e5 Nd5 3.Nf3 a6 4.Bd3 f6? 5.Qh5+ (−f3) g6 6.Qxg6+ hxg6 7.Bxg6 is
  checkmate.
- With no limit per move, 1.Bb5 (−e2) Qb8 (−c8 −b8)? 2.Qxd7 (−d2) is checkmate.
- 1.Bb5 (−e2) and 1.Bc4 (−e2) are playable for fun, but cost about a pawn.

## Limits of this analysis

The engine plays itself, so these numbers describe its play. People may find one
side easier. Its evaluation knows nothing special about trampling, and opening
scores come from looking about 9 half-moves ahead, so treat small differences as
rough.

## Reproduce it

`node analysis/summary.js` recomputes the balance and trampling tables from the
games in `games/`. `make simulate` builds the program that made them:

| File in `games/` | Command | Seeds |
| --- | --- | --- |
| `normal-chess.txt`, first 150 games | `./simulate play 0 0 75 120000 SEED` | 21, 22 |
| `normal-chess.txt`, the rest | `./simulate play 0 0 250 20000 SEED` | 1 to 4 |
| `one-piece-rule.txt`, first 150 games | `./simulate play 99 99 75 120000 SEED` | 21, 22 |
| `one-piece-rule.txt`, the rest | `./simulate play 99 99 250 20000 SEED` | 1 to 4 |
| `no-limit.txt` | `./simulate many play 99 99 250 20000 SEED` | 1 to 4 |
| `limit-3-each.txt` | `./simulate play 3 3 250 20000 SEED` | 1 to 4 |
| `limit-1-each.txt` | `./simulate play 1 1 250 20000 SEED` | 1 to 4 |
| `only-white-tramples.txt` | `./simulate play 99 0 150 20000 SEED` | 11, 12 |
| `only-black-tramples.txt` | `./simulate play 0 99 150 20000 SEED` | 11, 12 |

The program prints a few extra numbers per game that the files leave out.
`./simulate forced 99 5` searches for a forced win, `./simulate forcedb 99 4`
does it for Black after each first move, and `./simulate line 99 9 e2e4 e7e5`
scores an opening. Put `many` before the command for the no-limit rule.
