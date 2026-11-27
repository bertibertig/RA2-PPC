// Exports every function with the facts the module map needs, as JSON lines:
// entry, size, name, name source, callees, callers, referenced data
// addresses outside .text, referenced strings,
// called imports. Output path = first script argument (keep it under
// re/ghidra/, git-ignored: it holds strings from the game).
//   tools/ghidra_headless.sh run ExportFunctions.java re/ghidra/functions.jsonl
// @category RA2PPC
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.StringDataInstance;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.io.PrintWriter;
import java.util.*;

public class ExportFunctions extends GhidraScript {
    private static String esc(String s) {
        StringBuilder b = new StringBuilder();
        for (char c : s.toCharArray()) {
            if (c == '"' || c == '\\') b.append('\\').append(c);
            else if (c < 0x20 || c > 0x7e) b.append(String.format("\\u%04x", (int) c));
            else b.append(c);
        }
        return b.toString();
    }

    @Override
    public void run() throws Exception {
        Listing listing = currentProgram.getListing();
        ReferenceManager refs = currentProgram.getReferenceManager();
        try (PrintWriter out = new PrintWriter(getScriptArgs()[0], "UTF-8")) {
            for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
                Set<String> strings = new LinkedHashSet<>();
                Set<String> imports = new LinkedHashSet<>();
                Set<String> callees = new LinkedHashSet<>();
                List<Long> dataRefs = new ArrayList<>();
                for (Address a : f.getBody().getAddresses(true)) {
                    for (Reference r : refs.getReferencesFrom(a)) {
                        Address to = r.getToAddress();
                        if (r.getReferenceType().isData()
                                && currentProgram.getMemory().getBlock(to) != null
                                && !currentProgram.getMemory().getBlock(to).getName().equals(".text"))
                            dataRefs.add(to.getOffset());
                        Data d = listing.getDataAt(to);
                        if (d != null && d.hasStringValue()) {
                            String s = StringDataInstance.getStringDataInstance(d).getStringValue();
                            if (s != null && strings.size() < 12) strings.add(s);
                        }
                        Symbol sym = getSymbolAt(to);
                        if (sym != null && sym.isExternalEntryPoint() == false
                                && sym.getSource() == SourceType.IMPORTED
                                && r.getReferenceType().isCall())
                            imports.add(sym.getName());
                        if (sym != null && sym.isExternal()) imports.add(sym.getName());
                    }
                }
                for (Function c : f.getCalledFunctions(monitor)) {
                    if (c.isThunk() && c.getThunkedFunction(true) != null
                            && c.getThunkedFunction(true).isExternal())
                        imports.add(c.getThunkedFunction(true).getName());
                    else
                        callees.add(c.getEntryPoint().toString());
                }
                List<String> callers = new ArrayList<>();
                for (Function c : f.getCallingFunctions(monitor)) callers.add(c.getEntryPoint().toString());
                StringBuilder j = new StringBuilder();
                j.append("{\"entry\":\"").append(f.getEntryPoint()).append('"');
                j.append(",\"size\":").append(f.getBody().getNumAddresses());
                j.append(",\"name\":\"").append(esc(f.getName())).append('"');
                Namespace ns = f.getParentNamespace();
                j.append(",\"ns\":\"").append(ns == null || ns.isGlobal() ? "" : esc(ns.getName(true))).append('"');
                j.append(",\"source\":\"").append(f.getSymbol().getSource()).append('"');
                j.append(",\"thunk\":").append(f.isThunk());
                j.append(",\"callees\":[");
                int i = 0;
                for (String c : callees) j.append(i++ > 0 ? "," : "").append('"').append(c).append('"');
                j.append("],\"callers\":[");
                i = 0;
                for (String c : callers) j.append(i++ > 0 ? "," : "").append('"').append(c).append('"');
                j.append("],\"imports\":[");
                i = 0;
                for (String c : imports) j.append(i++ > 0 ? "," : "").append('"').append(esc(c)).append('"');
                j.append("],\"data\":[");
                i = 0;
                for (Long d : dataRefs) j.append(i++ > 0 ? "," : "").append(d);
                j.append("],\"strings\":[");
                i = 0;
                for (String s : strings) j.append(i++ > 0 ? "," : "").append('"').append(esc(s)).append('"');
                j.append("]}");
                out.println(j);
            }
        }
        println("RA2PPC exported");
    }
}
