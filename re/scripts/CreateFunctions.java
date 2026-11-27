// Creates functions at the addresses listed in a file (one hex address per
// line, e.g. from tools/vtable_targets.py) where Ghidra has none yet, then
// re-runs auto-analysis so their callees are found as well.
//   tools/ghidra_headless.sh run game.exe CreateFunctions.java re/ghidra/game.exe.vtargets
// @category RA2PPC
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import java.nio.file.*;

public class CreateFunctions extends GhidraScript {
    @Override
    public void run() throws Exception {
        int created = 0, existing = 0, failed = 0;
        for (String line : Files.readAllLines(Paths.get(getScriptArgs()[0]))) {
            line = line.trim();
            if (line.isEmpty()) continue;
            Address a = toAddr(Long.parseLong(line, 16));
            if (getFunctionAt(a) != null) { existing++; continue; }
            Function inside = getFunctionContaining(a);
            if (getInstructionAt(a) == null) {
                if (getDataAt(a) != null) removeDataAt(a);
                new DisassembleCommand(a, null, true).applyTo(currentProgram, monitor);
            }
            if (createFunction(a, null) != null) created++; else failed++;
            if (inside != null) println("RA2PPC split " + a + " was inside " + inside.getEntryPoint());
        }
        // Ghidra's "discovered" non-returning analysis marks operator new,
        // delete and NearByLocation non-returning again on every re-analysis
        // and cuts thousands of callers short (docs/findings.md).
        setAnalysisOption(currentProgram, "Non-Returning Functions - Discovered", "false");
        analyzeChanges(currentProgram);
        println("RA2PPC created=" + created + " existing=" + existing + " failed=" + failed
            + " functions=" + currentProgram.getFunctionManager().getFunctionCount());
    }
}
