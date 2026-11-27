// Removes the functions that start at the addresses listed in a file (one
// hex address per line): fragments Ghidra created inside a real function's
// body (found by the REA cross-check, docs/findings.md). Run
// CreateFunctions.java with the real entries afterwards.
//   tools/ghidra_headless.sh run game.exe RemoveFunctions.java <file>
// @category RA2PPC
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import java.nio.file.*;

public class RemoveFunctions extends GhidraScript {
    @Override
    public void run() throws Exception {
        int removed = 0, missing = 0;
        for (String line : Files.readAllLines(Paths.get(getScriptArgs()[0]))) {
            line = line.trim();
            if (line.isEmpty() || line.startsWith("#")) continue;
            Address a = toAddr(Long.parseLong(line, 16));
            Function f = getFunctionAt(a);
            if (f == null) { missing++; continue; }
            removeFunction(f);
            removed++;
        }
        println("RA2PPC removed=" + removed + " missing=" + missing
            + " functions=" + currentProgram.getFunctionManager().getFunctionCount());
    }
}
