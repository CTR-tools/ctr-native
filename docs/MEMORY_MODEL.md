# CTR Memory Model

CTR's runtime is built around the PlayStation 1 memory map. Native builds do
not run inside that hardware address space, but a lot of game code still relies
on the same allocation model, pointer packing, and scratchpad conventions.

## PS1 Address Spaces

| Region | Address Range | Size | Owner | Purpose |
|--------|---------------|------|-------|---------|
| Main RAM, cached | `0x80000000`-`0x801fffff` | 2 MiB | CPU | Executable, data, overlays, heap, game state |
| Main RAM, uncached | `0xa0000000`-`0xa01fffff` | 2 MiB mirror | CPU | Same physical RAM, uncached view |
| Scratchpad | `0x1f800000`-`0x1f8003ff` | 1 KiB | CPU | Fast temporary storage |
| VRAM | GPU-local | 1 MiB | GPU | Framebuffers, textures, CLUTs |
| SPU RAM | SPU-local | 512 KiB | SPU | Samples, music, voice data |

Retail code normally uses `0x80000000` addresses for main RAM. The address is a 32-bit CPU pointer, not a 24-bit pointer.
The 24-bit constraint appears in GPU primitive tags and ordering table links, not in ordinary CPU loads and stores.

## Resident Executable Memory

The main executable stays resident in RAM. `include/regionsEXE.h` maps its fixed data ranges as C structs.

See `docs/DATA_SECTIONS.md` for the full table. The NTSC-U retail executable has
these relevant ranges:

| Section | Address Range | Native Symbol |
|---------|---------------|---------------|
| `.rdata` | `0x80010000`-`0x800123df` | `rdata` |
| `.text` | `0x800123e0`-`0x8008099f` | function symbols |
| `.data` | `0x800809a0`-`0x8008cf6b` | `data` |
| `.sdata` | `0x8008cf6c`-`0x8008d667` | `sdata_static` |
| `.bss` | `0x8008d668`-`0x8009f6fc` | `bss` |

The named structs are layout maps. Their field offsets matter because retail code often cares about the address, not only the C field name.

## Overlay Regions

CTR has three overlay regions. Each region occupies a fixed RAM range and can be overwritten by one of several overlay binaries.

See `docs/OVERLAYS.md` for the overlay list.

The important memory rule is that only one overlay per region exists on PS1 at a time.
Native builds compile every overlay function into the host binary, but the game logic still tracks the currently resident overlay index.
Native code should not assume (for now) that "compiled in" means "logically resident."

## MEMPACK

`MEMPACK` is the main runtime heap allocator. It owns the dynamic memory left after the resident executable, static data, BSS, and largest relevant overlay region.

Startup calls:

```c
#define MEMPACK_SIZE 0x200000
MEMPACK_Init(MEMPACK_SIZE);
```

On PS1, `MEMPACK_Init` computes the heap start from the end of the largest
region 3 overlay:

```c
maxOverlayEnd = max(AH_EndOfFile, RB_EndOfFile, MM_EndOfFile, CS_EndOfFile);
startPtr = OVR_Region3 + align_up(maxOverlayEnd - OVR_Region3, 0x800);
packSize = ramSize - (startPtr & 0xffffff) - 0x800;
```

For NTSC-U 926:

| Symbol | Address |
|--------|---------|
| `OVR_Region3` | `0x800ab9f0` |
| largest region 3 end, `RB_EndOfFile` | `0x800ba548` |
| aligned mempack start | `0x800ba9f0` |
| mempack end | `0x801ff800` |
| mempack size | `0x144e10` |

That gives retail about 1.27 MiB of allocator space, not the full 2 MiB of main RAM.

### Low And High Allocation

Each mempack has two moving pointers:

| Field | Direction | Purpose |
|-------|-----------|---------|
| `firstFreeByte` | grows upward | Normal low-memory allocations |
| `lastFreeByte` | grows downward | High-memory allocations |

`MEMPACK_AllocMem` consumes from `firstFreeByte`.
`MEMPACK_AllocHighMem` consumes from `lastFreeByte`. `MEMPACK_GetFreeBytes` returns the gap between the two pointers.

`MEMPACK_PushState`, `MEMPACK_PopState`, and `MEMPACK_PopToState` bookmark and restore `firstFreeByte`.
`MEMPACK_ClearLowMem` resets the low side of the pack. `MEMPACK_ClearHighMem` resets the high side.

## Native MEMPACK

Native cannot use real `0x80000000` PS1 addresses directly for main RAM. Instead the platform layer owns a host-side backing arena and the game allocator consumes that arena through `MEMPACK_Init`.

The split is intentional:

| Layer | Responsibility |
|-------|----------------|
| Platform, `Platform_InitMempackArena` | Creates and clears the host backing storage, reports the exposed arena |
| Game, `MEMPACK_Init` | Keeps the retail allocator lifecycle and initializes `sdata->PtrMempack` from the platform-provided arena |

Native retains the retail `0xba9f0` start offset and `0x800` end guard, but
extends the backing storage by 6 MiB. The usable allocation window is derived from those values rather than hard-coded:

| Backing Buffer   | Exposed Mempack Window | Usable Size |
|------------------|------------------------|-------------|
| `0x800000` bytes | `0xba9f0`-`0x27f800` | `0x1c4e10` bytes |

The PS1 path does not call the platform arena hook; it computes the allocator window from retail overlay symbols.

## Native Model Arena

`platform/native_memory.c` also owns a 32 MiB host arena, outside MEMPACK, for custom
driver models with their rebuilt animations (`LOAD_CharacterModels.c`) and the garage
doors and reward crate that hubs borrow from other levels (`LOAD_BorrowedModels.c`). `LOAD_ResetModels` empties
it at each level load, after both let go of their models. It is a checkpoint region, so
quick states restore it together with the instances that point into it. It is the last
region, and a capture stores only its live part, so checkpoint sizes vary.

## Native VRAM

Native keeps the PS1-visible VRAM contract at `1024x512x16`, but the platform layer owns the host backing and presentation path.
The backing is `1024x1024` (`VRAM_HEIGHT`): rows from `VRAM_EXTENSION_Y` are an extension retail
never addresses. A texture page selects it with `TPAGE_EXTENSION_BIT` (0x800), which adds 512 rows to
the page; the CLUT field is unsigned in vertices, so palettes can sit there too. `native_vram_extension.c`
gives out its pages, and the palettes in its last one, to custom character and borrowed model textures. Quick
states store the whole backing, so their GPU state version changed.

| Layer | Responsibility |
|-------|----------------|
| Native renderer/platform | Owns the CPU VRAM mirror, OpenGL textures, uploads, and native presentation bridge |
| Game/GPU compatibility layer | Keeps retail `LoadImage`, `MoveImage`, `StoreImage`, draw packets, asset rects, and upload timing |

## Scratchpad

The PS1 scratchpad is 1 KiB:

```text
0x1f800000 - 0x1f8003ff
```

Native uses a process-local scratchpad buffer and routes `CTR_SCRATCHPAD_PTR`
through that runtime base. Retail absolute scratchpad addresses are translated
back to offsets from this buffer.

Scratchpad-heavy areas include:

- collision searches
- camera helpers
- RenderBucket setup and emission
- overlay 226 level rendering
- vehicle effects such as skid and warp dust helpers

Retail scratchpad offsets are often part of the algorithm. Reusing an offset too
early, or assuming scratchpad contents survive across a helper that retail would
overwrite, can cause parity bugs.

## 24-bit Primitive Links

PS1 CPU pointers are 32-bit, but GPU primitive and ordering-table links store
only a 24-bit address plus an 8-bit packet length:

```c
u32 addr : 24;
u32 size : 8;
```

Classic and PGXP use a bridge token for each 24-bit link. Keep these
packets retail-shaped and use the link bridge for host pointers.

Native records one-based scene entry indices in ordering slots and collects
command pointers in draw order. The first word of each native command holds
a signature and a 16-bit payload word count. The opcode stays in byte 7.
View and HUD boundary entries point to slots and carry no payload. Confirmed
and sampled scenes share this format. When a compatibility list receives a
native command, AddPrim converts its size to the legacy length before linking
it. PGXP binds the current draw buffers at level load and renderer changes
and releases its region metadata when tracking ends.

Native rejects linked ordering tables and unmarked commands. A view or HUD
marker is valid only inside the scene slot range. Native and Classic use the
affine path for ordinary packet coordinates. Commands that carry projected
positions supply their own depth.

## Texture storage

Asset uploads and snapshots retain 16-bit words. OpenGL converts those words
to an RGBA8 image at transfer time. RGB carries the five-bit color channels
and alpha carries the mask bit. Framebuffer feedback samples this image
directly. Indexed draws normally reuse decoded color and coverage layers.
When GPU writes make the CPU mirror stale or both cache sets are busy, the
shader reconstructs indices from the live image and reads palette colors
there. This preserves draw order without waiting for CPU readback.

The image retains page coordinates for overlapping writes, copies, palette
animation and feedback. Keep those address semantics when changing storage.
