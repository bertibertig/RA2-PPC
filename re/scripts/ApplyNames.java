// Applies the names of re/symbols/functions.csv (columns module,address,
// name,source_file,status,notes) to the current program: functions get the
// name (C++ "A::B" becomes namespace A, name B) and a plate comment with
// the source file and evidence. Only rows of this module with a name.
//   tools/ghidra_headless.sh run game.exe ApplyNames.java /abs/path/re/symbols/functions.csv
// @category RA2PPC
import ghidra.app.script.GhidraScript;
import ghidra.app.util.NamespaceUtils;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.nio.file.*;

public class ApplyNames extends GhidraScript {
    @Override
    public void run() throws Exception {
        String module = currentProgram.getName();
        int named = 0, missing = 0;
        for (String line : Files.readAllLines(Paths.get(getScriptArgs()[0]))) {
            String[] f = line.split(",", -1);
            if (f.length < 6 || !f[0].equals(module)) continue;
            Address a = toAddr(Long.parseLong(f[1].substring(2), 16));
            Function fn = getFunctionAt(a);
            if (fn == null) { missing++; continue; }
            if (!f[3].isEmpty()) fn.setComment("source: " + f[3] + " (" + f[5] + ")");
            if (f[2].isEmpty()) continue;
            String name = f[2].replaceAll("[^A-Za-z0-9_:~]", "_");
            int i = name.lastIndexOf("::");
            try {
                if (i > 0) {
                    Namespace ns = NamespaceUtils.createNamespaceHierarchy(name.substring(0, i), null,
                        currentProgram, SourceType.IMPORTED);
                    fn.setParentNamespace(ns);
                    fn.setName(name.substring(i + 2), SourceType.IMPORTED);
                } else {
                    fn.setName(name, SourceType.IMPORTED);
                }
                named++;
            } catch (Exception e) {
                println("RA2PPC cannot name " + a + " " + name + ": " + e.getMessage());
            }
        }
        println("RA2PPC names applied=" + named + " missing_functions=" + missing);
    }
}
