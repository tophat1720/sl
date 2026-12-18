# sl — New Hope edition

Mistyped `ls`? The original steam locomotive still goes by. Add `-i` to drive it yourself.

## Run it on Ubuntu

From this checkout, build and try the train without changing your shell.

```bash
sudo apt install build-essential libncurses-dev
make
./sl -i
```

Press **Space** to jump, **x** to crash, and **q** to get back to your shell.
The train automatically gets back on the rails after a crash. Add `-X` for snow.

| Command | What happens |
| --- | --- |
| `./sl` | The classic one-way trip |
| `./sl -i` | Stay at the controls until you quit |
| `./sl -X` | Take the North Pole Express through New Hope |
| `./sl -W` | The engineer takes a second look at your command |
| `./lll` or `./sl -L` | An extra-long train for people who usually type `ll` |
| `./lll -iX` | Keep the long train coming through the snow |

Each special trip accepts keys while it's on screen. Add `-i` to any of them for a continuous ride.
The classic flags still work, including `-l` for little, `-c` for the C51, `-a` for panic, `-F` for flight, and `-e` to enable Ctrl+C on the classic run.

## Controls

| Key | Action |
| --- | --- |
| Space or j | Jump |
| r or Left / Right | Reverse or choose direction |
| + / - or Up / Down | Shift through seven speeds |
| x | Crash and recover |
| c | Cycle through six paint schemes |
| s | Cycle through the sizes that fit |
| n | Switch the snow and holiday decorations on or off |
| w | Blow the whistle visually |
| b | Do a double take and back up |
| p | Pause and resume |
| ? or h | Show or close the controls |
| q or Ctrl+C | Leave the cab |

Try `./sl -icX` on a wide screen. Small SSH windows automatically get a shorter train.
The cab needs at least 24 columns and 9 rows. Set `NO_COLOR=1` for monochrome.

## Use the commands from anywhere

Run `make link` for both commands or `make link-lll` for only the extra-long train.
These create links in `~/.local/bin` pointing to the binary in this checkout.
The links follow your next build. Keep the checkout where it is and run `make unlink`
before moving or deleting it. An existing unrelated file blocks linking.

To give this directory priority in the current Bash session, run

```bash
export PATH="$HOME/.local/bin:$PATH"
hash -r
type -a sl lll
```

If Ubuntu's `sl` is installed, you can still run it as `/usr/games/sl`.
The links leave `ls`, your `ll` alias, and your shell startup files alone.

## Development

Run `make test` with Python 3 on Linux to exercise both commands in pseudoterminals.
The interactive scene lives in `cab.c` and reuses the train art in `sl.h`.
The classic animation lives in `sl.c`.

This fork builds on [Toyoda Masashi's sl](https://github.com/mtoyoda/sl).
The original license is in [LICENSE](LICENSE).

Copyright 1993,1998,2014 Toyoda Masashi (mtoyoda@acm.org)

![Classic steam locomotive](demo.gif)
