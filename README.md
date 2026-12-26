# Merge Market

You run a stall at a night market. Drag two of the same thing together to make the next one, serve your customers, and earn more than the stall next door.

**[Play it now](https://shiangchian.github.io/MergeMarket/)** on a phone or computer. Nothing to install. On a phone, use *Add to Home Screen* to keep it as an app that also works offline.

![The Chinese edition, a day at the market, a word card and a review](screens.png)

## Play now

**Play now** on the first screen opens a day right away: no lessons, no puzzles. Win and the next neighbor is one tap away, or use **Pick a neighbor** to start next to any of the ten, up to Legend. These days are saved and can be reviewed, but they do not change your level on the street.

## The street

There are ten stalls, one per level. Each one has three steps:

1. **Learn:** a short lesson on the table
2. **Solve:** at least three puzzles, out of 24 per level
3. **Earn more:** one day next to that level's neighbor, without hints or take-backs

Both stalls get the same crates and the same customers, so you both face the same luck. New rules arrive one at a time: boxes, room on the table, mixed crates, customers who leave, big merges, spice and the knife.

There is also an **apprentice**, who starts as a beginner and studies the days you spend next to it.

## Two editions

Switch between them at the top of the street.

- **Chinese:** the whole game in Traditional Chinese
- **English for learners:** press and hold any English word, or any picture on the table, to see its Chinese meaning, pronunciation, a short explanation and an example sentence. Every word you look up is saved to your list.

The dictionary has 513 entries and covers every English word in the game.

## Run it on a Mac

You need clang (Command Line Tools). SQLite is already part of macOS.

Open `main.c` in VS Code, press ▷ (Run C/C++ File) and pick clang. Or, in a terminal:

```
cc -o main main.c && ./main
```

It builds the game, starts it at `http://localhost:8650` and opens your browser.

## The database

Everything is stored in SQLite.

| File | What is in it |
|---|---|
| `docs/brain.db` | Trained weights and rating history, the levels, items, lessons, 240 puzzles and the dictionary |
| `market.db` | Your progress, puzzle attempts, days, every action, album, looked-up words and the apprentice's memory |

In the browser version, your database is saved on your device. The Data page shows every table and lets you download the file.

## How the neighbors learned

They start with the rules and random weights, work practice days, learn from the results, and repeat. The first generation earns about 350 coins a day under the hardest rules. The last one earns about 710 after 318,500 days.

- **Network:** looks at the goods, the boxes, the orders, the stock and the free room, and estimates how many coins are still to come
- **Search:** before a tap, Legend plays out many possible days with random crates and customers, and picks the step with the best average. It never sees what the crates will really give.
- **Training:** self-play, backpropagation and the Adam optimizer, all written in C

Every puzzle comes with a solution found by an exact solver, which also tells you as soon as a wrong merge has made the goal impossible.

## Files

| Path | Contents |
|---|---|
| `src/engine.c` | Rules, network and search |
| `src/train.c` | Practice days and learning |
| `src/course.c` | Lessons, levels, puzzle maker and solver |
| `src/api.c` | Game logic and database queries |
| `src/db.c` | SQLite access and tables |
| `src/words.txt`, `src/words.c` | The dictionary and its loader |
| `src/server.c`, `src/wasm.c` | Desktop server and browser build |
| `docs/` | The interface and the browser version. `art.js` draws every picture, `zh.js` holds the Chinese text |

To train again from zero, run `build/market train`, then `build/market course`, `build/market rate`, `build/market words` and `build/market pack`.

## Credits

Written by [shiangchian](https://github.com/shiangchian). Uses [SQLite](https://sqlite.org) and the [Lexend](https://github.com/googlefonts/lexend) typeface. Pronunciations are based on the [CMU Pronouncing Dictionary](http://www.speech.cs.cmu.edu/cgi-bin/cmudict).
