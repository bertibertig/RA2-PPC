# Licenses

RA2 PPC is licensed under the **GNU General Public License version 3**
(`LICENSE`), owner's decision 2026-11-27. This allows taking code from the
GPL-3 references below; nothing changes for the game itself: game code
and data stay outside the repository (AGENTS.md).

## References and how they may be used

Local checkouts in `RA2_REFS_DIR` (local.env, outside the repository).

| Reference | License | Use in this port |
|---|---|---|
| EA `CnC_Remastered_Collection` (Red Alert 1 / Tiberian Dawn source, 2020) | GPL-3 **with additional terms** (no EA trademarks, no claimed affiliation with EA, keep the copyright notice and terms, mark modified versions) | Code may be taken and adapted. Every file that contains EA code keeps EA's copyright header plus the additional terms and says that it is modified (`// Modified for RA2 PPC: ...`). |
| Vinifera (Tiberian Sun engine extension) | GPL-3 | Code may be taken and adapted with its copyright header. |
| OpenRA | GPL-3 | Format knowledge and code, with headers. |
| YRpp (Yuri's Revenge headers of Phobos) | **no license file** | Facts only (class layouts, offsets, function addresses, names). No code or header text is copied. |
| sp00nznet `redalert2-recomp` and `pcrecomp` (static recompilation) | MIT for their own host, tools and docs; the lifted C is a derivative of the exe and **not** covered | Facts from the docs (addresses, behaviour, pitfalls). Host or tool code only with the MIT notice; never the lifted (`gen*`) code. |
| ModEnc, XCC documentation | wiki/doc texts | Facts only. |

Names: the port is called "RA2 PPC"; it must not be presented as an EA or
Westwood product. "Command & Conquer", "Red Alert" and "Alarmstufe Rot" are
EA trademarks and appear only to name the game the port needs.

## Third-party code planned in the port

| Code | License |
|---|---|
| sdl2macos9 (submodule, from Siedler 4 PPC) | zlib |
| Bink decoder ported from FFmpeg 4.4 (`retro68/third_party/bink`, since m2.4; compat layer from Mana PPC) | LGPL-2.1+ (compatible with GPL-3) |
| Platform/ from Siedler 4 PPC, Mana PPC, JA2 PPC | the owner's own code; JA2's parts follow the JA2 source license (check before copying a JA2 file) |
