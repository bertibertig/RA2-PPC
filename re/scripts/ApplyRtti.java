// Applies the MSVC RTTI class list (re/symbols/classes.csv, from
// tools/pe_inventory.py) to the program: a label "<Class>::vftable" (with
// the sub-object offset when not 0) at every vtable, and the name
// "<Class>::vf<N>" (N = slot, hex) for every default-named function a
// vtable points to. Classes are processed base classes first, so an
// inherited, not overridden function keeps the name of the class that
// introduced it. Never renames a function that already has a non-default
// name (user or functions.csv names win).
//   tools/ghidra_headless.sh run game.exe ApplyRtti.java /abs/path/re/symbols/classes.csv
// @category RA2PPC
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.*;
import ghidra.program.model.symbol.*;
import java.nio.file.*;
import java.util.*;

public class ApplyRtti extends GhidraScript {
    static String clean(String s) {
        return s.replaceAll("[^A-Za-z0-9_:]", "_");
    }

    @Override
    public void run() throws Exception {
        String module = currentProgram.getName();
        List<String[]> rows = new ArrayList<>();
        for (String line : Files.readAllLines(Paths.get(getScriptArgs()[0]))) {
            String[] f = line.split(",", -1);
            if (f.length < 5 || !f[0].equals(module) || f[2].isEmpty()) continue;
            rows.add(f);
        }
        // fewer base classes = closer to the root
        rows.sort(Comparator.comparingInt(f -> f[4].isEmpty() ? 0 : f[4].split(" ").length));
        Memory mem = currentProgram.getMemory();
        MemoryBlock text = mem.getBlock(".text");
        SymbolTable st = currentProgram.getSymbolTable();
        int labels = 0, named = 0;
        for (String[] f : rows) {
            String cls = clean(f[1]);
            Address vt = toAddr(Long.parseLong(f[2].substring(2), 16));
            String lab = cls + "::vftable" + (f[3].equals("0") ? "" : "_" + f[3]);
            st.createLabel(vt, lab, SourceType.ANALYSIS);
            labels++;
            for (int i = 0; i < 4096; i++) {
                Address slot = vt.add(4L * i);
                if (!mem.contains(slot)) break;
                Address t = toAddr(mem.getInt(slot) & 0xffffffffL);
                if (!text.contains(t)) break;
                Function fn = getFunctionAt(t);
                if (fn == null || fn.getSymbol().getSource() != SourceType.DEFAULT) continue;
                fn.setName(cls + "::vf" + Integer.toHexString(i), SourceType.ANALYSIS);
                named++;
            }
        }
        println("RA2PPC rtti vtables=" + labels + " functions_named=" + named);
    }
}
