// Prints the disassembly of an address range, for code the decompiler
// could not recover (e.g. unrecovered jump tables).
// Usage (headless, -postScript): DumpRange.java <start-hex> <end-hex> [<table-hex> <entries>]
// With a table address, also prints that many 32-bit words from it.
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Instruction;

public class DumpRange extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] a = getScriptArgs();
        Address start = toAddr(Long.parseLong(a[0], 16));
        Address end = toAddr(Long.parseLong(a[1], 16));
        Address at = start;
        while (at.compareTo(end) < 0) {
            Instruction ins = getInstructionAt(at);
            if (ins == null) {
                disassemble(at);
                ins = getInstructionAt(at);
            }
            if (ins == null) {
                println(String.format("DUMP %s  .word 0x%08x", at, getInt(at)));
                at = at.add(4);
                continue;
            }
            println("DUMP " + at + "  " + ins);
            at = ins.getMaxAddress().add(1);
        }
        if (a.length >= 4) {
            Address t = toAddr(Long.parseLong(a[2], 16));
            int n = Integer.parseInt(a[3]);
            for (int i = 0; i < n; i++)
                println(String.format("DUMP table[%d] = 0x%08x", i, getInt(t.add(4L * i))));
        }
    }
}
