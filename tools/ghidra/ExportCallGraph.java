// Exports for every function address, name, size and directly called functions.
// Argument: output TSV file (not to be versioned). Virtual calls do not appear.
// @category Wargstone

import java.io.PrintWriter;
import java.util.stream.Collectors;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;

public class ExportCallGraph extends GhidraScript {

    @Override
    public void run() throws Exception {
        try (PrintWriter out = new PrintWriter(getScriptArgs()[0], "UTF-8")) {
            for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
                String callees = f.getCalledFunctions(monitor).stream()
                    .map(c -> c.getEntryPoint().toString())
                    .sorted()
                    .collect(Collectors.joining(","));
                out.println(f.getEntryPoint() + "\t" + f.getName(true) + "\t"
                    + f.getBody().getNumAddresses() + "\t" + callees);
            }
        }
    }
}
