// Decompiles every function of the program into one file per function,
// OUTDIR/<entry address>.c (e.g. 0x00546d10.c), with the function's name,
// its callers and callees in a header comment. Analysis aid for parallel
// work: agents grep the output instead of each starting Ghidra (the
// project lock lets only one headless run at a time). The output is the
// disassembled game: keep it in the git-ignored re/decomp-out/.
//   tools/ghidra_headless.sh run game.exe DecompileAll.java "$PWD/re/decomp-out/game.exe"
// @category RA2PPC
import ghidra.app.decompiler.*;
import ghidra.app.decompiler.parallel.*;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
import ghidra.util.task.TaskMonitor;
import java.io.*;
import java.util.*;

public class DecompileAll extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        File out = new File(args[0]);
        out.mkdirs();
        List<Function> funcs = new ArrayList<>();
        for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
            if (f.isThunk() || f.isExternal()) continue;
            String name = String.format("0x%08x.c", f.getEntryPoint().getOffset());
            if (new File(out, name).exists()) continue;
            funcs.add(f);
        }
        println("RA2PPC decompiling " + funcs.size() + " functions");
        final Program program = currentProgram;
        DecompileConfigurer config = d -> {
            d.toggleCCode(true);
            d.toggleSyntaxTree(false);
            d.setSimplificationStyle("decompile");
            d.openProgram(program);
        };
        DecompilerCallback<Void> cb = new DecompilerCallback<Void>(program, config) {
            @Override
            public Void process(DecompileResults r, TaskMonitor m) throws Exception {
                Function f = r.getFunction();
                StringBuilder sb = new StringBuilder();
                sb.append("// ").append(f.getName()).append(" @ ").append(f.getEntryPoint()).append('\n');
                StringBuilder callers = new StringBuilder();
                for (Function c : f.getCallingFunctions(m)) callers.append(' ').append(c.getEntryPoint());
                StringBuilder callees = new StringBuilder();
                for (Function c : f.getCalledFunctions(m)) callees.append(' ').append(c.getEntryPoint());
                sb.append("// callers:").append(callers).append('\n');
                sb.append("// callees:").append(callees).append('\n');
                if (r.decompileCompleted() && r.getDecompiledFunction() != null)
                    sb.append(r.getDecompiledFunction().getC());
                else
                    sb.append("// decompile failed: ").append(r.getErrorMessage()).append('\n');
                String name = String.format("0x%08x.c", f.getEntryPoint().getOffset());
                try (Writer w = new OutputStreamWriter(new FileOutputStream(new File(out, name)), "UTF-8")) {
                    w.write(sb.toString());
                }
                return null;
            }
        };
        cb.setTimeout(60);
        try {
            ParallelDecompiler.decompileFunctions(cb, funcs, monitor);
        } finally {
            cb.dispose();
        }
        println("RA2PPC done");
    }
}
