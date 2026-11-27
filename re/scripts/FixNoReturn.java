// Clears a wrong "non-returning" flag (arguments: hex addresses) and
// repairs the callers: Ghidra stopped disassembling each caller after the
// call, so the code behind every call site is disassembled again and the
// caller's body recomputed. Then analysis runs on the changes.
//   tools/ghidra_headless.sh run gamemd.exe FixNoReturn.java 7c8e17 7c8b3d
// List candidates first with ListNoReturn.java: a function with many
// callers that plainly returns (operator new, a search routine) is wrong.
// @category RA2PPC
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.util.*;

public class FixNoReturn extends GhidraScript {
    @Override
    public void run() throws Exception {
        int sites = repair(), callers = lastCallers;
        // Ghidra's "discovered" non-returning analysis marks operator new,
        // delete and NearByLocation non-returning again on every re-analysis
        // and cuts thousands of callers short (docs/findings.md): switch it
        // off, analyse, then clear the flags once more without analysing.
        setAnalysisOption(currentProgram, "Non-Returning Functions - Discovered", "false");
        analyzeChanges(currentProgram);
        repair();
        long bytes = 0;
        for (Function f : currentProgram.getFunctionManager().getFunctions(true)) bytes += f.getBody().getNumAddresses();
        println("RA2PPC noreturn fixed sites=" + sites + " callers=" + callers + " functions="
            + currentProgram.getFunctionManager().getFunctionCount() + " bytes=" + bytes);
    }

    private int lastCallers;

    private int repair() throws Exception {
        Set<Function> callers = new HashSet<>();
        int sites = 0;
        for (String arg : getScriptArgs()) {
            Function f = getFunctionAt(toAddr(Long.parseLong(arg.replace("0x", ""), 16)));
            if (f == null) { println("RA2PPC no function at " + arg); continue; }
            f.setNoReturn(false);
            for (Reference r : getReferencesTo(f.getEntryPoint())) {
                if (!r.getReferenceType().isCall()) continue;
                Instruction ins = getInstructionAt(r.getFromAddress());
                if (ins == null) continue;
                ins.setFlowOverride(ghidra.program.model.listing.FlowOverride.NONE);
                ins.clearFallThroughOverride();
                Address next = ins.getMaxAddress().add(1);
                if (getInstructionAt(next) == null) {
                    new DisassembleCommand(next, null, true).applyTo(currentProgram, monitor);
                }
                sites++;
                Function c = getFunctionContaining(r.getFromAddress());
                if (c != null) callers.add(c);
            }
        }
        for (Function c : callers) {
            CreateFunctionCmd.fixupFunctionBody(currentProgram, c, monitor);
        }
        lastCallers = callers.size();
        return sites;
    }
}
