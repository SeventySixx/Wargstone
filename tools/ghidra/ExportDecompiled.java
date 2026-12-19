// Exports the decompilation of chosen functions, for local study (the output must NOT be versioned). Arguments: output
// file, then hexadecimal addresses or names of global functions.
// @category Wargstone

import java.io.PrintWriter;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;

public class ExportDecompiled extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        try (PrintWriter out = new PrintWriter(args[0], "UTF-8")) {
            for (int i = 1; i < args.length; i++) {
                Function f = args[i].startsWith("0x") ? getFunctionAt(toAddr(args[i]))
                    : getGlobalFunctions(args[i]).stream().findFirst().orElse(null);
                if (f == null) {
                    out.println("// non trovata: " + args[i]);
                    continue;
                }
                int callers = 0;
                for (Reference r : getReferencesTo(f.getEntryPoint())) {
                    callers++;
                }
                out.println("// ===== " + f.getName(true) + " @ " + f.getEntryPoint() + " riferimenti=" + callers);
                out.println(decompiler.decompileFunction(f, 60, monitor).getDecompiledFunction().getC());
            }
        }
        decompiler.dispose();
    }
}
