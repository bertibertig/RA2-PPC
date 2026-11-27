// Creates functions at code addresses that are stored as 32-bit pointers
// in the initialized data sections (.rdata, .data) and that no function
// contains yet: callbacks, function tables, thread procs, message handlers.
// Pointers into the middle of an existing function (jump tables, return
// addresses) are skipped. Re-runs analysis on the changes.
//   tools/ghidra_headless.sh run game.exe ScanPointers.java
// @category RA2PPC
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.*;
import java.util.*;

public class ScanPointers extends GhidraScript {
    @Override
    public void run() throws Exception {
        Memory mem = currentProgram.getMemory();
        MemoryBlock text = mem.getBlock(".text");
        TreeSet<Long> cand = new TreeSet<>();
        for (MemoryBlock b : mem.getBlocks()) {
            String n = b.getName();
            if (!(n.equals(".rdata") || n.equals(".data")) || !b.isInitialized()) continue;
            Address a = b.getStart();
            while (a.add(3).compareTo(b.getEnd()) <= 0) {
                long v = mem.getInt(a) & 0xffffffffL;
                Address t = toAddr(v);
                if (text.contains(t) && getFunctionContaining(t) == null) cand.add(v);
                a = a.add(4);
            }
        }
        int created = 0, failed = 0;
        for (long v : cand) {
            Address t = toAddr(v);
            if (getFunctionContaining(t) != null) continue;   // created meanwhile
            if (getInstructionAt(t) == null) {
                if (getDataAt(t) != null) continue;           // defined data in .text: leave it
                new DisassembleCommand(t, null, true).applyTo(currentProgram, monitor);
                if (getInstructionAt(t) == null) { failed++; continue; }
            }
            if (createFunction(t, null) != null) created++; else failed++;
        }
        analyzeChanges(currentProgram);
        println("RA2PPC pointers candidates=" + cand.size() + " created=" + created + " failed=" + failed
            + " functions=" + currentProgram.getFunctionManager().getFunctionCount());
    }
}
