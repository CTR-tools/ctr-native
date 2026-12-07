# CTR Data Section Architecture

CTR's main executable keeps several resident data regions in fixed PS1 RAM
addresses.

## Main EXE Regions

Resident game globals are defined as ordinary C variables in their owning
modules under `game/` and declared in `include/common.h`. On PS1 matching
builds, `CTR_PSX_MATCH_SECTION(...)` and
`metadata/retail/ntsc-u-926/exe_layout.json` place each global's section at its
exact retail RAM address.

| Section | Address Range | Ownership | Purpose |
|---------|---------------|-----------|---------|
| `.rdata` | `0x80010000`-`0x800123df` | Per-module read-only constants and string tables | Read-only compiler data: strings, jump tables, format strings, lookup constants |
| `.text` | `0x800123e0`-`0x8008099f` | Per-module functions | Resident executable code |
| `.data` | `0x800809a0`-`0x8008cf6b` | Per-module initialized globals | Initialized global objects and metadata tables |
| `.sdata` | `0x8008cf6c`-`0x8008d667` | Per-module small initialized globals | Small data globals addressed through `$gp` on PS1 |
| `.sbss` / `.bss` | `0x8008d668`-`0x8009f6fc` | Per-module zero-initialized globals | Zero-initialized runtime storage (small `$gp`-relative and regular BSS) |

## `.rdata`

`.rdata` contains constant data emitted by the original compiler. It includes
model lookup names like `"crash"` and `"oxide"`, file path strings, UI format
strings, switch jump tables, and other constants owned by the resident modules
that reference them.

## `.data`

`.data` contains initialized resident globals owned directly by their
respective modules (`game/BOTS.c`, `game/CAM.c`, `game/DecalFont.c`,
`game/HOWL/*.c`, `game/UI/*.c`, `game/Vehicle/*.c`, etc.). This includes
character metadata, level metadata, menus, rendering tables, audio tables, and
pointers into other resident sections.

Pointers in `.data` may legally point into `.rdata`. For example,
`MetaDataCharacters[].name_Debug` points at character model-name strings in
`.rdata`.

## `.sdata` and `.sbss`

`.sdata` and `.sbss` contain small globals reached through the MIPS `$gp`
register on PS1 (under `-G8`). Owning modules declare them with
`CTR_PSX_MATCH_SECTION(".sdata.<sym>")` or `CTR_PSX_MATCH_SECTION(".sbss.<sym>")`
so PS1 matching places them at their exact retail `$gp` offsets, while native
PC builds treat them as ordinary C globals without any monolithic struct wrapper.
