# x86 oracle

Runs single functions of the original `game.exe` (Red Alert 2 1.006) in
Unicorn, so a reconstructed function can be checked byte for byte against
the original x86 code (AGENTS.md, "Testing"; Phase 0). Ported from
Siedler 4 PPC's `tools/x86oracle/`.

## Running

Nothing is installed system-wide; uv fetches the pinned packages:

    uv run -q --with unicorn==2.1.1 --with pefile python -I tools/x86oracle/test_lcw.py [CASES]
    uv run -q --with unicorn==2.1.1 --with pefile python -I tools/x86oracle/test_crc32.py
    RA2_VOXEL_TEST=1 RA2_VOXEL_OUT=DIR tools/host_run.sh      # host dumps first
    uv run -q --with unicorn==2.1.1 --with pefile python -I tools/x86oracle/test_voxel.py DIR

The exe is taken from `RA2_INSTALL_DIR` (environment or `local.env`, read
through `tools/local-env.sh`); `game.exe` sits directly in that folder.
`Oracle(["gamemd.exe"])` loads Yuri's Revenge instead, and
`Oracle(modules, directory=...)` any other PE set.

## Tests

| File | Function(s) | Check |
|---|---|---|
| `test_lcw.py` | `0x00534B50` LCW_Uncompress, `0x00534D40` LCW_Comp | constructed streams with every LCW command at every destination alignment vs. `lcw_ref.py` (port of EA's `LCWUNCMP.CPP`, whole destination window and return value); game-compressed random data round-tripped through both decompressors |
| `test_crc32.py` | `0x00494190` CRC-32 update | against `zlib.crc32`, direct and chained |
| `test_modify_damage.py` | `0x0047E1C0` Modify_Damage | random and rules.ini warheads, armors, distances against the port's formula with rounding toward zero (the game's control word 0x0E7F, `call(..., fpcw=0x0E7F)`) |
| `test_voxel.py` | the voxel library (`0x00716F40` .. `0x007178E0`, loaders, rasterizers) | the whole render path of 0x006D24E0 and 0x006D2810 on real models from `local.mix` (fake FileClass) at 32 facings; colour/depth buffer and rectangle vs. the host build's dumps (`retro68/RA2/Voxtest.cpp`) |

`lcw_ref.py` contains EA code and carries EA's header and additional terms
(docs/licenses.md).

## API

```python
from oracle import Oracle
o = Oracle()                         # maps game.exe at 0x00400000
buf = o.alloc(0x1000)                # bump allocator in a private heap
o.write(buf, data); o.read(buf, n); o.read_u32(addr, count); o.write_u32(addr, v)
eax, edx = o.call(addr, ecx=..., edx=..., stack=[arg1, arg2, ...])
```

`stack` lists the pushed arguments first argument first; the return
address is a magic address that ends emulation. One `call` covers every
MSVC 6 convention, because the callee's own epilogue pops what it must:

| Convention | Call |
|---|---|
| `__cdecl`, `__stdcall` | `o.call(f, stack=[a, b, c])` |
| `__thiscall` (member functions) | `o.call(f, ecx=this, stack=[a, b])` |
| `__fastcall` (ECX, EDX, rest on the stack, callee pops) | `o.call(f, ecx=a, edx=b, stack=[c])` |
| Custom register conventions (Westwood asm) | set EBX/ESI/EDI with `o.uc.reg_write(UC_X86_REG_ESI, v)` before `call` (it only sets EAX=0, ECX, EDX, ESP, EBP); for an argument in EAX, call a small `mov eax, imm32; jmp rel32` thunk written to `alloc`ed memory |

Returns `(EAX, EDX)` (64-bit results: `EDX:EAX`). Floating-point results in
ST(0) are read with `o.uc.reg_read(UC_X86_REG_FP0)`. The x87 control word is
set to 0x027F (53-bit precision) like a Windows thread start.

A virtual function's address comes from the class vtable in
`re/symbols/classes.csv` (`read_u32(vtable + 4 * slot)`).

Stubs:

- `o.stub(addr, func, pop=0)` replaces a function inside the exe with
  `func(oracle, args) -> EAX` (`args` are the 8 stack words after the return
  address; `pop` = argument bytes a stdcall/fastcall callee pops). Use it
  for the exe's own `operator new`/`malloc` (the CRT is linked statically,
  so these are ordinary functions in game.exe, not imports), for asserts,
  and for anything that touches global state the test does not set up.
- `o.stub_import("KERNEL32.dll!GetTickCount", func, pop=0)` answers an
  import. Every unresolved import is a trap: calling it raises
  `ImportTrap` with the import's name.

## Limitations

- Only the PE image is mapped: no Windows loader, no CRT startup, no static
  constructors, no TLS, heap, DirectX or Win32. Globals hold their initial
  values from the file (`.data`), or zero (`.bss`); set up what a function
  reads with `write`/`write_u32`.
- Pure or nearly pure functions only (decoders, blitters, math, `Random`,
  CRCs); anything else needs its callees stubbed.
- `call` raises if the function does not return within `max_insns`
  (default 50 million; Unicorn would otherwise stop silently with a
  garbage EAX), on an unmapped access, and on an unresolved import.
- One flat 32-bit segment model; FS points at a minimal TEB (SEH chain end,
  self pointer) so MSVC's exception frames work, but no exception is ever
  dispatched.
- Memory is shared between calls; reset buffers between cases.

## Known behavior of the original

- LCW_Comp (`0x00534D40`) mis-encodes inputs of 0 or 1 bytes: it reads past
  the end of the source and emits a 0xFFFF-byte fill. The round-trip test
  starts at 2 bytes.
- LCW_Uncompress's long fill (0xFE) aligns to the destination address and
  stores two words per step, so it may write up to 4 bytes past the run
  (later commands overwrite them) and underflows for counts below the
  alignment padding (1-4). The test compares the whole destination window,
  so a reconstruction must reproduce the extra stores or prove they never
  matter.
