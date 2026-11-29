# LINE BOY for MSX2+

A five-world MSX2+ cartridge demake of LINE BOY. Forest, Desert, Cave, Ghost
and Volcano are played in that order. Stomp the boss three times to open
each exit. Jump over or stomp the smaller enemies and collect stars for
points.

Use the cursor keys and Space, or joystick port 1 and trigger A.
Space/trigger also starts the game, retries the current world after a loss,
or advances after clearing a world.

```sh
make
openmsx -machine 'C-BIOS_MSX2+_JP' -cart build/lineboy.rom
```

The build needs SDCC (Z80), sdasz80, Make and Python 3. It produces a 16 KiB
unbanked cartridge with an entry at `0x4040`. The V9958 draws SCREEN 5
(256 × 212, 16 colors). The camera updates entering bitmap strips and
uses VDP registers 26/27 to scroll, with a separate sprite layer.
The 60 Hz gameplay clock is independent of the 30 Hz render cap.
No BIOS, recordings, or MP3s are needed by the ROM.

`tools/assets.py` precomputes the five layouts from the rustgames inclusive
mulberry32 logic and seed formula. The playable level uses the original
2,048-pixel horizontal coordinate system and Q4 movement; vertical
projection and art are adapted to the smaller display. The soundtrack is
an original PSG score with three loops and two jingles. The BIOS VBlank
hook advances playback; effects temporarily use channel C.

```sh
make debug
openmsx -machine 'C-BIOS_MSX2+_JP' -cart build/lineboy-debug.rom -script tools/verify.tcl
```

Run these commands from `msx/`. The verification script uses keyboard
input for movement and jump, and stage positioning in the debug build to
exercise all five boss fights and exit gates. It writes screenshots and
an audio capture under `build/`. The release cartridge excludes those
debug commands.
