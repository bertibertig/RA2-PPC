// Prints function counts after auto-analysis (headless post-script).
// @category RA2PPC
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;

public class CountFunctions extends GhidraScript {
    @Override
    public void run() throws Exception {
        int total = 0, thunks = 0, lib = 0;
        long bytes = 0;
        for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
            total++;
            if (f.isThunk()) thunks++;
            if (f.getSymbol().getSource().toString().equals("IMPORTED") || f.getName().startsWith("_")) lib++;
            bytes += f.getBody().getNumAddresses();
        }
        println("RA2PPC functions=" + total + " thunks=" + thunks + " libish=" + lib + " bytes=" + bytes);
    }
}
