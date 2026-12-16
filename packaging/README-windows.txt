Crash Team Racing Expanded Windows x86 {{VERSION}} build

Game assets are not included.

Normal setup:
- Put your own
   NTSC-U retail CTR disc image in the assets folder next to crash_team_racing_expanded.exe:

  assets/
    ctr-u.bin

- Run:

  crash_team_racing_expanded.exe

The disc image must be the common single-track raw PSX BIN layout:
MODE2/2352 sectors, with the data track starting at byte 0.
A cooked 2048-byte ISO does not preserve the XA/STR sector data needed for
audio and video playback.

Extracted asset override:

Extracted files are optional and mostly useful for development, modding, and
debugging. If present, they override files from ctr-u.bin.

Windows requirements:
- Windows x86 or x86_64
- OpenGL 3.3 capable GPU/driver

No MSYS2 install is required to run this release build.

Local patch import:
- Open Options > Custom Content > Import > Xdelta patch.
- The game reads BIGFILE entries directly. The standalone xdelta3 decoder
  is included in assets/tools for offline use. See assets/tools/README.txt.

The Vanilla and Expanded presets are in resources/presets. The game saves
your settings in config.ini and controls.ini next to the executable.
