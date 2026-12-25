// Decompile every function in the current program to one C file.
// Usage (headless): -postScript DumpDecompiled.java <output.c>
// @category Export

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;

import java.io.PrintWriter;

public class DumpDecompiled extends GhidraScript {
    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        String out = args.length > 0 ? args[0] : "decompiled.c";
        DecompInterface d = new DecompInterface();
        d.openProgram(currentProgram);
        int total = 0, named = 0, failed = 0;
        try (PrintWriter w = new PrintWriter(out, "UTF-8")) {
            w.println("// " + currentProgram.getName() + "  language=" + currentProgram.getLanguageID());
            FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
            while (it.hasNext() && !monitor.isCancelled()) {
                Function f = it.next();
                if (f.isExternal() || f.isThunk()) continue;
                total++;
                if (!f.getName().startsWith("FUN_")) named++;
                DecompileResults r = d.decompileFunction(f, 60, monitor);
                w.println("\n// ===== " + f.getName() + " @ " + f.getEntryPoint() + " =====");
                if (r != null && r.decompileCompleted()) {
                    w.println(r.getDecompiledFunction().getC());
                } else {
                    failed++;
                    w.println("// decompile failed: " + (r == null ? "null" : r.getErrorMessage()));
                }
            }
        }
        d.dispose();
        println("DUMP: functions=" + total + " named=" + named + " failed=" + failed + " -> " + out);
    }
}
