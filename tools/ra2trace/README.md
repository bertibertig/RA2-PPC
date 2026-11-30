# ra2trace

Per-frame trace of the units and infantry of the running reference game
(`game.exe` 1.006 under ra2ref). A Windows console program that runs in the
reference's Wine prefix next to the game: it finds `game.exe` with a
Toolhelp snapshot, opens it with `PROCESS_VM_READ | PROCESS_QUERY_INFORMATION`
and polls `ReadProcessMemory` (no debugger attach, the game keeps running).
Whenever the frame counter changes it writes one CSV row per object.

## Build

```bash
i686-w64-mingw32-gcc -O2 -Wall -static -o ra2trace.exe tools/ra2trace/ra2trace.c
```

Put the `.exe` in the scratchpad or `.ra2ref-out/`, never in the repository.

## Run

```
usage: ra2trace [--exe game.exe] [--objects N] [--frames N] [--seconds S]
                [--types MTNK,E1] [--wait] [--stopfile PATH] [--layout] OUT.csv
```

`tools/ra2ref.sh wine` does not work for this: `proton run` never returns
and the program's output never appears while the game runs. Use Proton's
`wine` binary on the reference prefix directly (same wineserver as the
game):

```bash
export WINEPREFIX=$RA2REF_DIR/compatdata/pfx WINEDEBUG=-all DISPLAY=:80
W=$PROTON_DIR/files/bin/wine
$W ra2trace.exe --layout                      # seed, frame, vector headers
setsid $W ra2trace.exe --stopfile "Z:$PWD/stop" "Z:$PWD/trace.csv" 2>trace.err &
touch stop                                    # ends the trace
```

Start it after the game loop runs (the seed is read once at the start;
Init_Random writes it when the scenario starts). At the reference's
skirmish speed (~62 game frames/s) it missed no frame with ~30 objects.

## Output

A `# game ... seed 0x... start_frame N` line, then the header and one row
per object and frame:

| Column | Source (game.exe 1.006) |
|---|---|
| frame | 0x00A40D2C |
| ms | GetTickCount since the tracer started |
| kind, idx | U = units (DynamicVectorClass at 0x00866198: +4 Items, +0x10 Count), I = infantry (0x00A35E48), A = aircraft (0x00A40398, type +0x5AC) |
| obj, type, id | object pointer; type +0x5AC (unit) / +0x5A8 (infantry); type ID at type +0x24 |
| house | +0x1B4 |
| x, y, z, cell_x, cell_y | Coord +0x88/+0x8C/+0x90 (leptons), cell = coord >> 8 |
| face_des, face_init, face_t0, face_tleft | body FacingClass +0x2E0: +0 desired, +4 initial, +8 timer start frame, +0x10 timer length |
| tur_* | turret FacingClass +0x2F8, same fields |
| mission | +0x98 |
| dest, dest_vtbl, dest_w24 | FootClass destination +0x494, its vtable, its dword +0x24 (a CellClass: low word X, high word Y of the cell) |
| path0..path3 | FootClass PathDirections +0x4D0 (int; 0 = -Y, clockwise, 2 = +X, 4 = +Y; -1 ends) |
| facing_hex, turret_hex | the 0x18 bytes of each FacingClass, only in rows where they changed |

FacingClass as seen in the trace: the current facing is not stored; while
the timer runs (`face_tleft` frames from `face_t0`) it is interpolated from
`face_init` to `face_des`; +0x14 holds ROT * 256 (MTNK: 0x0500).
