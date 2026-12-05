// Applica i simboli generati da tools/ghidra_symbols.py o tools/lua_bindings.py. Argomento: file TSV.
// Rinomina solo funzioni con nome predefinito: i nomi assegnati a mano restano.
//@category Wargstone

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.CommentType;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Namespace;
import ghidra.program.model.symbol.SourceType;
import ghidra.program.model.symbol.SymbolTable;

public class ApplyClassSymbols extends GhidraScript {

    @Override
    public void run() throws Exception {
        SymbolTable symbols = currentProgram.getSymbolTable();
        int labels = 0, renamed = 0, created = 0, kept = 0, comments = 0, failed = 0;
        for (String line : Files.readAllLines(Paths.get(getScriptArgs()[0]), StandardCharsets.UTF_8)) {
            String[] f = line.split("\t", -1);
            Address at = toAddr(Long.parseLong(f[1], 16));
            Namespace owner = null;
            if (!f[2].isEmpty()) {
                owner = symbols.getNamespace(f[2], currentProgram.getGlobalNamespace());
                if (owner == null) {
                    owner = symbols.createClass(currentProgram.getGlobalNamespace(), f[2], SourceType.IMPORTED);
                }
            }
            if (f[0].equals("label")) {
                if (symbols.getSymbol(f[3], at, owner) == null) {
                    symbols.createLabel(at, f[3], owner, SourceType.USER_DEFINED);
                    labels++;
                }
                setPlateComment(at, f[4]);
                continue;
            }
            // Le funzioni raggiunte solo dalle vtable possono non essere ancora disassemblate.
            if (getInstructionAt(at) == null && (!disassemble(at) || getInstructionAt(at) == null)) {
                println("non disassemblabile: " + at);
                failed++;
                continue;
            }
            Function function = getFunctionAt(at);
            if (function == null) {
                function = createFunction(at, null);
                if (function == null) {
                    println("funzione non creata: " + at);
                    failed++;
                    continue;
                }
                created++;
            }
            if (f[0].equals("function")) {
                if (function.getSymbol().getSource() == SourceType.DEFAULT) {
                    function.getSymbol().setNameAndNamespace(f[3],
                        owner != null ? owner : currentProgram.getGlobalNamespace(), SourceType.USER_DEFINED);
                    renamed++;
                } else {
                    kept++;
                }
            } else {
                comments++;
            }
            currentProgram.getListing().setComment(at, CommentType.PLATE, f[4]);
        }
        println("RISULTATO labels=" + labels + " renamed=" + renamed + " created=" + created
            + " kept=" + kept + " shared=" + comments + " failed=" + failed);
    }
}
