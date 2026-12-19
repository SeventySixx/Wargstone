// Report on the state of the automatic analysis (does not modify the program).
// Argument: output folder. The vtables are candidates found with a heuristic.
// @category Wargstone

import java.io.PrintWriter;
import java.util.*;
import java.util.regex.*;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.Reference;

public class ExportAnalysisReport extends GhidraScript {

    @Override
    public void run() throws Exception {
        String out = getScriptArgs()[0];
        Listing listing = currentProgram.getListing();
        FunctionManager functions = currentProgram.getFunctionManager();

        // 32-bit words in the data sections: value -> addresses that contain it.
        Map<Long, List<Address>> pointers = new HashMap<>();
        for (String name : new String[] { ".data", ".rodata", ".sdata" }) {
            MemoryBlock block = getMemoryBlock(name);
            for (long off = 0; off + 4 <= block.getSize(); off += 4) {
                Address at = block.getStart().add(off);
                long value = getInt(at) & 0xffffffffL;
                pointers.computeIfAbsent(value, k -> new ArrayList<>()).add(at);
            }
        }

        MemoryBlock text = getMemoryBlock(".text");
        AddressSet textSet = new AddressSet(text.getStart(), text.getEnd());
        long instructionBytes = 0;
        for (Instruction i : listing.getInstructions(textSet, true)) {
            instructionBytes += i.getLength();
        }
        long bodyBytes = 0;
        int total = 0;
        for (Function f : functions.getFunctions(textSet, true)) {
            bodyBytes += f.getBody().intersect(textSet).getNumAddresses();
            total++;
        }
        Map<String, Integer> bookmarks = new TreeMap<>();
        currentProgram.getBookmarkManager().getBookmarksIterator()
            .forEachRemaining(b -> bookmarks.merge(b.getTypeString() + "/" + b.getCategory(), 1, Integer::sum));

        // g++ v2 RTTI names: <length><name>.
        Pattern rtti = Pattern.compile("([0-9]+)([A-Za-z_][A-Za-z0-9_]*)");
        int names = 0, referenced = 0, withVtable = 0;
        try (PrintWriter w = new PrintWriter(out + "/rtti.tsv", "UTF-8")) {
            w.println("name\tname_address\ttypeinfo_functions\tvtable_slot_candidates");
            // Short names end up in .sdata (small data).
            for (String section : new String[] { ".rodata", ".sdata" }) {
                MemoryBlock block = getMemoryBlock(section);
                byte[] data = new byte[(int) block.getSize()];
                block.getBytes(block.getStart(), data);
                int start = 0;
                for (int p = 0; p < data.length; p++) {
                    if (data[p] != 0) continue;
                    Matcher m = rtti.matcher(new String(data, start, p - start, "ISO-8859-1"));
                    int begin = start;
                    start = p + 1;
                    if (!m.matches() || Integer.parseInt(m.group(1)) != m.group(2).length()) continue;
                    names++;
                    Address at = block.getStart().add(begin);
                    Set<Address> users = new TreeSet<>();
                    for (Reference r : getReferencesTo(at)) {
                        Function f = functions.getFunctionContaining(r.getFromAddress());
                        if (f != null) users.add(f.getEntryPoint());
                    }
                    List<Address> slots = new ArrayList<>();
                    for (Address user : users) {
                        slots.addAll(pointers.getOrDefault(user.getOffset(), List.of()));
                    }
                    if (!users.isEmpty()) referenced++;
                    if (!slots.isEmpty()) withVtable++;
                    w.println(m.group(2) + "\t" + at + "\t" + users + "\t" + slots);
                }
            }
        }

        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        int failed = 0;
        try (PrintWriter w = new PrintWriter(out + "/decompile_failures.tsv", "UTF-8")) {
            for (Function f : functions.getFunctions(textSet, true)) {
                monitor.checkCancelled();
                DecompileResults r = decompiler.decompileFunction(f, 30, monitor);
                if (!r.decompileCompleted()) {
                    failed++;
                    w.println(f.getEntryPoint() + "\t" + r.getErrorMessage().replaceAll("[ \t\r\n]+", " "));
                }
            }
        }
        decompiler.dispose();

        try (PrintWriter w = new PrintWriter(out + "/summary.txt", "UTF-8")) {
            w.println("language=" + currentProgram.getLanguageID());
            w.println("text_bytes=" + text.getSize());
            w.println("instruction_bytes=" + instructionBytes);
            w.println("function_body_bytes=" + bodyBytes);
            w.println("functions=" + total);
            w.println("decompile_failures=" + failed);
            w.println("rtti_names=" + names);
            w.println("rtti_referenced=" + referenced);
            w.println("rtti_with_vtable_candidate=" + withVtable);
            bookmarks.forEach((k, v) -> w.println("bookmark " + k + "=" + v));
        }
    }
}
