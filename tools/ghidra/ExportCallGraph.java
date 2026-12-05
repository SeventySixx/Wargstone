// Esporta per ogni funzione indirizzo, nome, dimensione e funzioni chiamate direttamente.
// Argomento: file TSV di output (da non versionare). Le chiamate virtuali non compaiono.
//@category Wargstone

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
