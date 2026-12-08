# Duel Days '98

An unofficial Game Boy Advance fan game, built with [Butano](https://github.com/GValiente/butano). It is a Magic: The Gathering RPG set in a small Japanese town in autumn 1998, the week Urza's Saga came out. It is inspired by the setting of the manga *Destroy All Humans. They Can't Be Regenerated.*

Walk around town, visit the **Duel Days** card shop and get a starter deck from the owner. Then challenge the regulars to games played under the real Magic rules, with real cards.

![title](docs/title.png) ![town](docs/town.png)
![dialogue](docs/dialogue.png) ![battle](docs/battle2.png)

## What's in this first version

* **Player character and overworld.** The town and the card shop interior, with grid movement, a camera, NPCs, signs, warps and a START menu (deck, card binder, record, save to SRAM).
* **Visual-novel dialogue.** Portraits with expressions, typewriter text, a name box and choice menus.
* **Card battles.** A rules engine for Magic as played in 1998 (details below), with a cursor-driven interface in the style of the Yu-Gi-Oh! GBA games.
* **Opponents.**
  * **Tetsu Hayami** is the rival you can challenge. He plays a red goblin and burn ("Sligh") deck.
  * **Rin Shirase** is the second opponent, a blue control player. You can talk to her, but her duel is locked for a future update ("beat Tetsu first").
* **Card binder.** Browse every card in the pool, with filters by color and for playable cards, and read the full oracle text of each.

The characters, story, town and all art are original. The manga's characters do not appear.

## Cards

The card pool uses real Magic cards. Gameplay data and oracle text come from [Scryfall](https://scryfall.com/docs/api). No official card art is used. Each card gets a small procedurally drawn icon based on its type and color.

* **Pool:** every paper card legal in the game's timeframe, using the Scryfall query `date<=1998-10-12 game:paper -is:funny`. That is **3,383 cards**, from Alpha through Urza's Saga, which was released 1998-10-12.
* Scryfall hides the 7 cards Wizards of the Coast removed in 2020 (for example *Crusade*), so they are not in the pool.
* **Playable cards:** the oracle text of each card is compiled into engine bytecode by `tools/compile_cards.py`. A card is playable only if every line of its rules text is supported. **1,160 cards (about 34%)** are currently playable. The rest can be viewed in the binder ("view" cards), and support grows as the compiler learns more templates.
* The engine follows the *current* Comprehensive Rules (oracle text uses modern wording). This includes:
  * the stack, priority, triggered abilities in APNAP order and state-based actions
  * combat: first strike, trample, multiple blockers, evasion and other keywords
  * the 1998-era Paris mulligan

## Controls

| Where | Keys |
|---|---|
| Overworld | D-pad move (hold B to run), A talk/examine, START menu |
| Dialogue | A/B advance, D-pad + A choose |
| Battle | D-pad move the cursor, A act on a card (play/cast/activate/details), R card details, START pass priority |
| Attacks | A toggle attacker, L all/none, START confirm |
| Blocks | A cycle which attacker to block, B clear, START confirm |
| Binder | Up/Down scroll, L/R page, SELECT filter, A details, B back |

In battle, you only stop for priority when you can do something useful:
* your main phases
* responding to your opponent's spells
* combat tricks
* instants at the end of your opponent's turn

## Building

You need the [Wonderful Toolchain](https://wonderful.asie.pl/) (`target-gba`) or devkitARM, plus Python 3 with Pillow.

```sh
git submodule update --init         # butano
python3 tools/fetch_cards.py        # optional: refresh tools/data/cards_1998.json from Scryfall
python3 tools/compile_cards.py      # regenerates src/card_db.cpp
python3 tools/make_assets.py        # regenerates graphics/ and generated headers
make -j8                            # -> duel_days_98.gba
```

## Tests

* `make -C test sim && test/bin/sim 1000 1` runs the rules engine natively, with AddressSanitizer and UBSan. It plays thousands of AI-vs-AI games using the preconstructed decks and random two-color decks.
* `make -C test runner` builds a small headless [mGBA](https://mgba.io/) runner. It plays the ROM from a scripted key sequence and saves screenshots. It was used for end-to-end and random-input checks of the title, intro, overworld, dialogue, binder and battle screens.

## Layout

```
src/engine/   portable rules engine, AI, decks (no Butano)
src/game/     GBA scenes: title/intro, overworld, dialogue, battle, binder
src/card_db.cpp  generated card database
tools/        Scryfall fetcher, oracle-text compiler, procedural art generators
test/         host simulator and headless mGBA runner
```

*Magic: The Gathering* is a trademark of Wizards of the Coast. This is a non-commercial fan project and is not affiliated with or endorsed by Wizards of the Coast or by the manga's creators.
