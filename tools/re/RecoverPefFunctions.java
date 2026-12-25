// Recovers functions that a PEF program reaches only through function
// pointers, and names unnamed functions from their traceback tables.
//
// PowerPC code calls through transition vectors ("TVectors"): pairs of words
// (code address, TOC pointer) in the data section. Ghidra doesn't create
// functions for code reached only this way. This script finds every pair whose
// first word points into an executable block and whose second word is the
// program's TOC value, and creates a function there.
//
// It then renames each FUN_ function after the first traceback-table name
// (a 16-bit length followed by ".Name") that follows its entry point.
// @category Analysis

import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.SourceType;

import java.util.HashMap;
import java.util.Map;

public class RecoverPefFunctions extends GhidraScript {

    private boolean isCode(Address a) {
        MemoryBlock b = currentProgram.getMemory().getBlock(a);
        return b != null && b.isExecute();
    }

    @Override
    protected void run() throws Exception {
        Memory mem = currentProgram.getMemory();
        // Pass 1: find the most common second word among (code, x) pairs: the TOC.
        Map<Long, Integer> tocVotes = new HashMap<>();
        for (MemoryBlock b : mem.getBlocks()) {
            if (b.isExecute() || !b.isInitialized()) continue;
            for (Address a = b.getStart(); a.add(8).compareTo(b.getEnd()) <= 0; a = a.add(4)) {
                long w0 = mem.getInt(a) & 0xFFFFFFFFL, w1 = mem.getInt(a.add(4)) & 0xFFFFFFFFL;
                Address t = toAddr(w0);
                MemoryBlock tb = mem.getBlock(toAddr(w1));
                boolean tocInData = tb != null && !tb.isExecute() && tb.isInitialized();
                if ((w0 & 3) == 0 && isCode(t) && tocInData) tocVotes.merge(w1, 1, Integer::sum);
            }
        }
        long toc = -1;
        int best = 0;
        for (Map.Entry<Long, Integer> e : tocVotes.entrySet())
            if (e.getValue() > best) { best = e.getValue(); toc = e.getKey(); }
        println("TOC guess: 0x" + Long.toHexString(toc) + " (" + best + " vectors)");

        // Pass 2: create functions at every TVector's code address.
        int created = 0;
        for (MemoryBlock b : mem.getBlocks()) {
            if (b.isExecute() || !b.isInitialized()) continue;
            for (Address a = b.getStart(); a.add(8).compareTo(b.getEnd()) <= 0; a = a.add(4)) {
                long w0 = mem.getInt(a) & 0xFFFFFFFFL, w1 = mem.getInt(a.add(4)) & 0xFFFFFFFFL;
                if (w1 != toc || (w0 & 3) != 0) continue;
                Address t = toAddr(w0);
                if (!isCode(t) || getFunctionAt(t) != null) continue;
                Function inside = getFunctionContaining(t);
                if (inside != null) {
                    // A pointer into the middle of a function means Ghidra merged two;
                    // split by shrinking the old body.
                    removeFunction(inside);
                    new CreateFunctionCmd(inside.getEntryPoint()).applyTo(currentProgram, monitor);
                }
                disassemble(t);
                if (new CreateFunctionCmd(t).applyTo(currentProgram, monitor)) created++;
            }
        }
        println("created " + created + " functions from TVectors");

        // Pass 3: name FUN_ functions from the next traceback name after the entry.
        int named = 0;
        for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
            if (!f.getName().startsWith("FUN_")) continue;
            String name = tracebackName(f.getEntryPoint());
            if (name != null) {
                f.setName(name, SourceType.ANALYSIS);
                named++;
            }
        }
        println("named " + named + " functions from traceback tables");
    }

    private String tracebackName(Address start) throws Exception {
        Memory mem = currentProgram.getMemory();
        MemoryBlock b = mem.getBlock(start);
        Address end = b.getEnd();
        Address a = start;
        for (int i = 0; i < 0x8000 && a.add(3).compareTo(end) < 0; i++, a = a.add(1)) {
            int len = ((mem.getByte(a) & 0xFF) << 8) | (mem.getByte(a.add(1)) & 0xFF);
            if (len < 3 || len > 64 || mem.getByte(a.add(2)) != '.') continue;
            if (a.add(2 + len).compareTo(end) > 0) continue;
            StringBuilder sb = new StringBuilder();
            boolean ok = true;
            for (int k = 1; k < len; k++) {
                char c = (char) (mem.getByte(a.add(2 + k)) & 0xFF);
                if (!(Character.isLetterOrDigit(c) || c == '_')) { ok = false; break; }
                sb.append(c);
            }
            if (ok && sb.length() > 0) {
                // Stop at the first traceback name: it belongs to this function only
                // if no other function starts before it.
                Function next = getFunctionAfter(start);
                if (next != null && next.getEntryPoint().compareTo(a) < 0) return null;
                return "_" + sb;
            }
        }
        return null;
    }
}
