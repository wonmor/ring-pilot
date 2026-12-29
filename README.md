# Ring Pilot

A small flying game for the PS Vita, made as a starter project for writing your own Vita games. Fly through the rings and keep away from the storms.

![Ring Pilot](screenshot.png)

| Button | What it does |
|---|---|
| Left stick or D-pad | Fly |
| X | Start, or fly again |
| Start | Pause |

Each ring in a row is worth more, up to 50 points. Missing one starts the count again. You have three shields, and the storms come faster and more often.

## Play it

**On a computer:** install [Vita3K](https://vita3k.org), a free Vita emulator, then open `ring-pilot.vpk` from the [releases page](https://github.com/wonmor/ring-pilot/releases) with it. On the keyboard, use the arrow keys, X, and Enter for Start.

**On a Vita with custom firmware:** copy `ring-pilot.vpk` over with VitaShell and install it. It has not been tried on a real Vita yet, so please open an issue to say how it went.

## Build it

Install [VitaSDK](https://vitasdk.org) and its `libvita2d` package, then:

```
export VITASDK=/path/to/vitasdk
cmake -S . -B build
cmake --build build
```

This makes `build/ring-pilot.vpk`.

## Make it yours

- `src/game.h`: speeds, sizes, shields and how often things appear. Start here.
- `src/game.c`: the rules. It has no Vita code, so you can test it on your computer.
- `src/main.c`: drawing, buttons, sound and the saved best score.
- `make_assets.py`: draws the icon, home screen pictures and font sheet. Run `python3 make_assets.py FONT.ttf`; it needs Pillow.
- `CMakeLists.txt`: the name and the ID. Give your own game a different `TITLE_ID`, or it will replace this one.

Test the rules without a Vita:

```
gcc -o test_game tests/test_game.c src/game.c -lm && ./test_game
```

## License

MIT. The letters in `assets` are drawn from Google Sans, under the SIL Open Font License in `assets/FONT-LICENSE.txt`.

Ring Pilot is not connected to Sony. PS Vita is a trademark of Sony Interactive Entertainment.
