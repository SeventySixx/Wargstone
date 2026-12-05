// Per ogni funzione luaapi_* elenca le stringhe referenziate (non modifica il programma).
// Argomento: file TSV di output.
//@category Wargstone

import java.io.PrintWriter;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.Reference;

public class ExportLuaStrings extends GhidraScript {

    @Override
    public void run() throws Exception {
        MemoryBlock rodata = getMemoryBlock(".rodata");
        try (PrintWriter out = new PrintWriter(getScriptArgs()[0], "UTF-8")) {
            for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
                if (!f.getName().startsWith("luaapi_")) {
                    continue;
                }
                String name = f.getName().substring("luaapi_".length());
                out.println(name + "\t");
                for (Instruction i : currentProgram.getListing().getInstructions(f.getBody(), true)) {
                    for (Reference r : i.getReferencesFrom()) {
                        Address to = r.getToAddress();
                        if (!rodata.contains(to)) {
                            continue;
                        }
                        StringBuilder text = new StringBuilder();
                        for (Address a = to; text.length() < 120; a = a.add(1)) {
                            int c = getByte(a) & 0xff;
                            if (c < 32 || c > 126) {
                                break;
                            }
                            text.append((char) c);
                        }
                        if (text.length() > 3) {
                            out.println(name + "\t" + text);
                        }
                    }
                }
            }
        }
    }
}
