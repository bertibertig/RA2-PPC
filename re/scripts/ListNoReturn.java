// Lists the functions marked non-returning, with their size and number of
// callers: a wrongly non-returning function truncates every caller after
// the call. Analysis aid.
//   tools/ghidra_headless.sh run gamemd.exe ListNoReturn.java
// @category RA2PPC
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;

public class ListNoReturn extends GhidraScript {
    @Override
    public void run() throws Exception {
        int n = 0;
        for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
            if (!f.hasNoReturn()) continue;
            n++;
            println("RA2PPC noreturn " + f.getEntryPoint() + " " + f.getName() + " size="
                + f.getBody().getNumAddresses() + " callers=" + f.getCallingFunctions(monitor).size());
        }
        println("RA2PPC noreturn total=" + n);
    }
}
