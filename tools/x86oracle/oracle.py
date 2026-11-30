"""x86 oracle: runs single functions of the original Red Alert 2 executable
(game.exe 1.006) in Unicorn (ported from Siedler 4 PPC's oracle).

Loads game.exe (and optionally further PE modules) at their image bases (a
module whose base is taken is relocated with its .reloc table), resolves
imports between the loaded modules through their export tables and points
every other import at a trap that stops emulation with the import's name.
Gives the function a stack and a return address that stops emulation, and
returns EAX/EDX plus access to memory. game.exe links the MSVC 6 CRT
statically, so CRT helpers (memcpy, __ftol, ...) run as original code; call
only pure functions, or stub what they import (see README.md).

    from oracle import Oracle
    o = Oracle()                                     # game.exe from RA2_INSTALL_DIR
    o.call(addr, stack=[a, b])                       # cdecl / stdcall
    o.call(addr, ecx=this, stack=[arg])              # __thiscall
    o.call(addr, ecx=a, edx=b, stack=[c])            # __fastcall

Run through uv so nothing is installed system-wide:
    uv run -q --with unicorn==2.1.1 --with pefile python -I tools/x86oracle/test_lcw.py
"""

import os
import struct
import subprocess

import pefile
from unicorn import (Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE, UC_HOOK_MEM_INVALID,
                     UcError)
from unicorn.x86_const import (UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_EDX,
                               UC_X86_REG_ESP, UC_X86_REG_EBP, UC_X86_REG_EIP,
                               UC_X86_REG_FPCW, UC_X86_REG_FS, UC_X86_REG_GDTR,
                               UC_X86_REG_SS, UC_X86_REG_DS, UC_X86_REG_ES)

PAGE = 0x1000
TRAP_BASE = 0x3C000000     # one 16-byte slot per unresolved import
TRAP_SIZE = 0x00100000
RETURN_MAGIC = 0x3E000000  # mapped, never executed: emulation stops here
STACK_TOP = 0x3F000000
STACK_SIZE = 0x00100000
TEB_BASE = 0x3D000000     # thread environment block: fs:[0] SEH chain end
HEAP_BASE = 0x40000000
HEAP_SIZE = 0x04000000
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def _align(n):
    return (n + PAGE - 1) & ~(PAGE - 1)


def exe_dir():
    """RA2_INSTALL_DIR from the environment or local.env; game.exe and
    gamemd.exe sit directly in that folder."""
    d = os.environ.get("RA2_INSTALL_DIR") or subprocess.run(
        ["bash", "-c", '. tools/local-env.sh; printf %s "$RA2_INSTALL_DIR"'],
        cwd=ROOT, capture_output=True, text=True).stdout
    if not d:
        raise RuntimeError("RA2_INSTALL_DIR is not set (local.env, see local.env.example)")
    return d


class ImportTrap(RuntimeError):
    pass


class Oracle:
    def __init__(self, modules=("game.exe",), directory=None):
        directory = directory or exe_dir()
        self.uc = Uc(UC_ARCH_X86, UC_MODE_32)
        self.images = {}          # name -> (base, pefile.PE)
        self.exports = {}         # (dll lower, name) -> address
        self._mapped = []
        for m in modules:
            self._load(m, os.path.join(directory, m))
        self.uc.mem_map(TRAP_BASE, TRAP_SIZE)
        self.uc.mem_map(RETURN_MAGIC, PAGE)
        self.uc.mem_map(STACK_TOP - STACK_SIZE, STACK_SIZE)
        self.uc.mem_map(HEAP_BASE, HEAP_SIZE)
        self._heap_next = HEAP_BASE
        # MSVC's C++ frames link themselves into fs:[0]; give them a TEB
        # whose SEH chain ends at 0xFFFFFFFF and whose self pointer is set.
        self.uc.mem_map(TEB_BASE, PAGE)
        self.uc.mem_write(TEB_BASE, struct.pack("<I", 0xFFFFFFFF))
        self.uc.mem_write(TEB_BASE + 0x18, struct.pack("<I", TEB_BASE))
        # 32-bit mode: FS needs a GDT descriptor. Entry 1: TEB (data, DPL 3);
        # entry 2: flat 4 GB data (DPL 0) for SS/DS/ES, which must stay
        # 32-bit once a GDT is loaded.
        def desc(base, limit, access):
            return (limit & 0xFFFF) | ((base & 0xFFFFFF) << 16) | (access << 40) \
                | (((limit >> 16) & 0xF) << 48) | (0xC << 52) | ((base >> 24) << 56)
        gdt = TEB_BASE + 0x800
        self.uc.mem_write(gdt, struct.pack("<QQQ", 0, desc(TEB_BASE, 0, 0xF2),
                                           desc(0, 0xFFFFF, 0x92)))
        self.uc.reg_write(UC_X86_REG_GDTR, (0, gdt, 24 - 1, 0))
        self.uc.reg_write(UC_X86_REG_SS, 2 << 3)
        self.uc.reg_write(UC_X86_REG_DS, 2 << 3)
        self.uc.reg_write(UC_X86_REG_ES, 2 << 3)
        self.uc.reg_write(UC_X86_REG_FS, (1 << 3) | 3)
        self._traps = {}
        self._stubs = {}
        self._link()
        self.uc.hook_add(UC_HOOK_CODE, self._trap_hook, begin=TRAP_BASE, end=TRAP_BASE + TRAP_SIZE - 1)
        self.uc.hook_add(UC_HOOK_MEM_INVALID, self._bad_access)
        self._bad = None

    def _bad_access(self, uc, access, address, size, value, _):
        self._bad = (address, uc.reg_read(UC_X86_REG_EIP))
        return False

    def _load(self, name, path):
        pe = pefile.PE(path)
        base = pe.OPTIONAL_HEADER.ImageBase
        size = _align(pe.OPTIONAL_HEADER.SizeOfImage)
        while any(lo < base + size and base < hi for lo, hi in self._mapped):
            base += 0x01000000
        if base != pe.OPTIONAL_HEADER.ImageBase:
            pe.relocate_image(base)
        self.uc.mem_map(base, size)
        self.uc.mem_write(base, pe.get_memory_mapped_image(ImageBase=base)[:size])
        self._mapped.append((base, base + size))
        self.images[name] = (base, pe)
        if hasattr(pe, "DIRECTORY_ENTRY_EXPORT"):
            for s in pe.DIRECTORY_ENTRY_EXPORT.symbols:
                key = s.name.decode() if s.name else "#%d" % s.ordinal
                self.exports[(name.lower(), key)] = base + s.address

    def _link(self):
        slot = TRAP_BASE
        for name, (base, pe) in self.images.items():
            for entry in getattr(pe, "DIRECTORY_ENTRY_IMPORT", []):
                dll = entry.dll.decode()
                for imp in entry.imports:
                    key = imp.name.decode() if imp.name else "#%d" % imp.ordinal
                    target = self.exports.get((dll.lower(), key))
                    if target is None:
                        target = slot
                        self._traps[slot] = f"{dll}!{key}"
                        slot += 16
                    # imp.address is the IAT slot at the original image base
                    iat = imp.address - pe.OPTIONAL_HEADER.ImageBase + base \
                        if imp.address >= pe.OPTIONAL_HEADER.ImageBase else imp.address
                    self.uc.mem_write(iat, struct.pack("<I", target))

    def _trap_hook(self, uc, address, size, _):
        if address in self._stubs:
            func, pop = self._stubs[address]
            esp = uc.reg_read(UC_X86_REG_ESP)
            words = struct.unpack("<9I", uc.mem_read(esp, 36))
            uc.reg_write(UC_X86_REG_EAX, func(self, list(words[1:])) & 0xFFFFFFFF)
            uc.reg_write(UC_X86_REG_ESP, esp + 4 + pop)
            uc.reg_write(UC_X86_REG_EIP, words[0])
            return
        self._hit = self._traps.get(address, hex(address))
        uc.emu_stop()

    def export(self, module, name):
        return self.exports[(module.lower(), name)]

    def base(self, module):
        return self.images[module][0]

    def alloc(self, size, fill=b"\0"):
        addr = self._heap_next
        self._heap_next += (size + 15) & ~15
        self.uc.mem_write(addr, fill * size)
        return addr

    def stub_import(self, qualified, func, pop=0):
        """Answers an unresolved import ("MSVCRT.dll!malloc") with
        func(oracle, args) -> EAX; pops `pop` argument bytes (stdcall)."""
        hits = [a for a, n in self._traps.items() if n.lower() == qualified.lower()]
        if not hits:
            raise KeyError(qualified)
        for addr in hits:       # one slot per importing module
            self._stubs[addr] = (func, pop)

    def stub_crt(self):
        """Bump-allocator malloc/new and no-op free/delete for MSVCRT
        imports of loaded DLLs (cdecl, the caller pops). game.exe links the
        CRT statically and imports none of these; stub its internal malloc
        with stub(addr, ...) instead."""
        alloc = lambda o, a: o.alloc(max(a[0], 1))
        for name, func in (("malloc", alloc), ("??2@YAPAXI@Z", alloc),
                           ("free", lambda o, a: 0), ("??3@YAXPAX@Z", lambda o, a: 0)):
            try:
                self.stub_import("MSVCRT.dll!" + name, func)
            except KeyError:
                pass

    def stub(self, addr, func, pop=0):
        """Replaces the function at addr inside a module."""
        def hook(uc, address, size, _):
            esp = uc.reg_read(UC_X86_REG_ESP)
            words = struct.unpack("<9I", uc.mem_read(esp, 36))
            uc.reg_write(UC_X86_REG_EAX, func(self, list(words[1:])) & 0xFFFFFFFF)
            uc.reg_write(UC_X86_REG_ESP, esp + 4 + pop)
            uc.reg_write(UC_X86_REG_EIP, words[0])
        self.uc.hook_add(UC_HOOK_CODE, hook, begin=addr, end=addr)

    def call(self, addr, ecx=0, edx=0, stack=(), max_insns=50_000_000, fpcw=0x27F):
        """Calls addr; `stack` are the pushed arguments, first argument first.
        Works for cdecl, stdcall, thiscall (ecx) and fastcall (ecx, edx)."""
        esp = STACK_TOP - 0x100
        words = [RETURN_MAGIC] + list(stack)
        esp -= 4 * len(words)
        self.uc.mem_write(esp, struct.pack("<%dI" % len(words), *[w & 0xFFFFFFFF for w in words]))
        self.uc.reg_write(UC_X86_REG_ESP, esp)
        self.uc.reg_write(UC_X86_REG_EBP, 0)
        self.uc.reg_write(UC_X86_REG_ECX, ecx & 0xFFFFFFFF)
        self.uc.reg_write(UC_X86_REG_EDX, edx & 0xFFFFFFFF)
        self.uc.reg_write(UC_X86_REG_EAX, 0)
        # Windows starts threads with the x87 in 53-bit precision (control
        # word 0x27F); Unicorn's default is 64 bits. In game the first ftol
        # (0x0077F110) leaves 0x0E7F (53 bits, chop): pass fpcw=0x0E7F.
        self.uc.reg_write(UC_X86_REG_FPCW, fpcw)
        self._hit = None
        self._bad = None
        try:
            self.uc.emu_start(addr, RETURN_MAGIC, count=max_insns)
        except UcError as err:
            where = f" (access {self._bad[0]:#x} at eip {self._bad[1]:#x})" if self._bad else ""
            raise RuntimeError(f"emulation of {addr:#x} failed: {err}{where}") from err
        if self._hit:
            raise ImportTrap(f"{addr:#x} called unresolved import {self._hit}")
        eip = self.uc.reg_read(UC_X86_REG_EIP)
        if eip != RETURN_MAGIC:
            # Unicorn stops silently when `count` runs out.
            raise RuntimeError(f"{addr:#x} did not return within {max_insns} instructions "
                               f"(stopped at eip {eip:#x}); raise max_insns")
        return (self.uc.reg_read(UC_X86_REG_EAX), self.uc.reg_read(UC_X86_REG_EDX))

    def read(self, addr, size):
        return bytes(self.uc.mem_read(addr, size))

    def write(self, addr, data):
        self.uc.mem_write(addr, bytes(data))

    def read_u32(self, addr, count=1):
        values = list(struct.unpack("<%dI" % count, self.uc.mem_read(addr, 4 * count)))
        return values[0] if count == 1 else values

    def write_u32(self, addr, values):
        if isinstance(values, int):
            values = [values]
        self.uc.mem_write(addr, struct.pack("<%dI" % len(values), *[v & 0xFFFFFFFF for v in values]))
