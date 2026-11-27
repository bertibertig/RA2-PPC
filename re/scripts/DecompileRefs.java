// Decompiles every function that references a string containing the given
// text, or the function at/containing an address (0x...). Output goes to
// stdout between RA2PPC markers. Analysis aid only: the output is the
// disassembled game and must not be committed.
//   tools/ghidra_headless.sh run DecompileRefs.java "CDRomDrive.cfg"
//   tools/ghidra_headless.sh run DecompileRefs.java 0x0041a2b0
//   tools/ghidra_headless.sh run DecompileRefs.java callers:0x0041a2b0
//   tools/ghidra_headless.sh run DecompileRefs.java refs:0x006bb391
// Several arguments may be given; each function is printed once.
// @category RA2PPC
import ghidra.app.decompiler.*;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.StringDataInstance;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.Reference;
import java.util.*;

public class DecompileRefs extends GhidraScript {
    @Override
    public void run() throws Exception {
        Set<Function> funcs = new LinkedHashSet<>();
        Listing listing = currentProgram.getListing();
        for (String arg : getScriptArgs()) {
        if (arg.startsWith("refs:")) {
            for (Reference r : getReferencesTo(toAddr(arg.substring(5)))) {
                Function f = getFunctionContaining(r.getFromAddress());
                println("RA2PPC ref " + r.getFromAddress() + " " + r.getReferenceType()
                        + " in " + (f == null ? "?" : f.getName()));
                if (f != null) funcs.add(f);
            }
        } else if (arg.startsWith("callers:")) {
            Function callee = getFunctionContaining(toAddr(arg.substring(8)));
            for (Reference r : getReferencesTo(callee.getEntryPoint())) {
                Function f = getFunctionContaining(r.getFromAddress());
                if (f != null) {
                    println("RA2PPC call " + r.getFromAddress() + " in " + f.getName());
                    funcs.add(f);
                }
            }
        } else if (arg.startsWith("0x")) {
            Address a = toAddr(arg);
            Function f = getFunctionContaining(a);
            if (f == null) f = createFunction(a, null); // e.g. a window proc only referenced as data
            if (f != null) funcs.add(f);
        } else {
            for (Data d : listing.getDefinedData(true)) {
                if (!d.hasStringValue()) continue;
                String s = StringDataInstance.getStringDataInstance(d).getStringValue();
                if (s == null || !s.toLowerCase().contains(arg.toLowerCase())) continue;
                println("RA2PPC string " + d.getAddress() + " \"" + s + "\"");
                for (Reference r : getReferencesTo(d.getAddress())) {
                    Function f = getFunctionContaining(r.getFromAddress());
                    if (f != null) funcs.add(f);
                }
            }
        }
        }
        DecompInterface di = new DecompInterface();
        di.openProgram(currentProgram);
        for (Function f : funcs) {
            DecompileResults res = di.decompileFunction(f, 120, monitor);
            println("RA2PPC function " + f.getEntryPoint() + " " + f.getName());
            if (res.decompileCompleted())
                println(res.getDecompiledFunction().getC());
            println("RA2PPC end");
        }
        di.dispose();
    }
}
