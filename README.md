# Final Fantasy for 3DS

> **Version 1.1.** Not tried on a real console yet; tested in an emulator.

The NES game, recompiled to run directly on the New 3DS. It is not an emulator. 

![cover](images/cover.png)
![bottom screen](images/bottom-screen.png)

## Support

Donations are very much appreciated, but never required: ☕ [ko-fi.com/mercuryuwu](https://ko-fi.com/mercuryuwu)

## Download

- [Download 1.1 (.zip)](downloads/FinalFantasy-3DS-v1.1.zip): `.cia` for FBI and `.3dsx` for the Homebrew Launcher.

**No ROM is included.** You need your own copy: Final Fantasy (USA) for the NES, 256 KB, sha1 without the 16-byte header `c9cfbf5455085e198dce039298b083cd6fc88bce`.

## Install

Your New 3DS, New 3DS XL or New 2DS XL needs custom firmware (Luma3DS).
1. Unzip the download.
2. Put your ROM (any file name) in `/3ds/FinalFantasy/` on the SD card.
3. Install `FinalFantasy.cia` with FBI, or start `FinalFantasy.3dsx` from the Homebrew Launcher.

## New in 1.1

- New bottom screen: the map with the party beside it, what to do next, and one red dot where to go (the door, the stairs or the person).
- Battles show every enemy's HP in place of the map.
- START skips dialogue. In menus and on the map it is the normal START.
- It always opens on slot 1. Save and Load slots from older versions still work.
- The icon is the game's cover.

## New in 1.0

- First full release: the same build as 0.5, with a new version number.
- The bottom screen always opens on the Map.
- Since 0.4: touch pages Map (where to go next, stairs, chests), Party, Items and Save.
- Since 0.3: speed 1x to 4x on X. The music keeps its normal speed.

## Controls

| 3DS | Game |
|---|---|
| D-Pad or Circle Pad | D-Pad |
| A / B / START / SELECT | the same |
| X | Speed 1x, 2x, 3x, 4x |
| START during a talk | Skip it |
| L / R | Screen size |

Bottom screen: Map, Items, Save and the speed. Touch the map to see all of it, or a character for stats, equipment and spells.

## Report a bug

Open a [bug report](../../issues/new?template=bug_report.yml) with your 3DS model, the app version, `/3ds/FinalFantasy/log.txt` and a photo of the screen.

## Build it yourself

See [source/BUILD.txt](source/BUILD.txt). It needs your own ROM. Code made from the ROM is not in this repository.

## More 3DS ports

- [Beetle Adventure Racing! (N64)](https://github.com/MercuryUwU/beetle-adventure-racing-3ds)
- [Ogre Battle 64: Person of Lordly Caliber (N64)](https://github.com/MercuryUwU/ogre-battle-64-3ds)
- [Quest 64 (N64)](https://github.com/MercuryUwU/quest-64-3ds)
- [Blast Corps (N64)](https://github.com/MercuryUwU/blast-corps-3ds)
- [Hybrid Heaven (N64)](https://github.com/MercuryUwU/hybrid-heaven-3ds)
- [Chase H.Q. II (Genesis)](https://github.com/MercuryUwU/chase-hq-2-3ds)
- [007 The World Is Not Enough (N64)](https://github.com/MercuryUwU/007-the-world-is-not-enough-3ds)
- [1080 Snowboarding (N64)](https://github.com/MercuryUwU/1080-snowboarding-3ds)
- [Super Robot Taisen 64 (N64)](https://github.com/MercuryUwU/super-robot-taisen-64-3ds)
- **Final Fantasy (NES)** ⬅ this repo
- [Sonic The Hedgehog (Genesis)](https://github.com/MercuryUwU/sonic-the-hedgehog-3ds)
- [Sonic The Hedgehog 2 (Genesis)](https://github.com/MercuryUwU/sonic-the-hedgehog-2-3ds)
- [Digimon Rumble Arena (PS1)](https://github.com/MercuryUwU/digimon-rumble-arena-3ds)

## Credits and licenses

- 3DS port and testing: [MercuryUwU](https://github.com/MercuryUwU)
- [ff1-recomp](https://github.com/dr-pepper-408/ff1-recomp) by dr-pepper-408 (MIT)
- [devkitPro](https://github.com/devkitPro), libctru and citro2d
- Icon and banner: made from the game's cover
- Bottom screen font: DejaVu Sans Bold (Bitstream Vera licence)

License: MIT (see LICENSE), following ff1-recomp. Other licenses are in [licenses](licenses).

Final Fantasy is a trademark of its owners. This is a free fan project, not made, approved or supported by the game's publishers. Please don't ask for ROMs or share them.
