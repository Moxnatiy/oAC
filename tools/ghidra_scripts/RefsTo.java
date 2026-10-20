// Every reference to the given addresses (or to the symbols with these exact
// names): from-address, reference type, and the containing function.
//
//   analyzeHeadless ghidra_projects acs -process acs.exe -noanalysis -readOnly \
//     -scriptPath tools/ghidra_scripts -postScript RefsTo.java out.txt 0x14155a5c8 "FolderEncrypter::keys"
//
// @category OpenAsetto

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.Symbol;

import java.io.PrintWriter;
import java.util.ArrayList;
import java.util.List;

public class RefsTo extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 2) {
            printerr("needed: <output file> <address or symbol> [more...]");
            return;
        }
        try (PrintWriter out = new PrintWriter(args[0], "UTF-8")) {
            for (int i = 1; i < args.length; ++i) {
                List<Address> targets = new ArrayList<>();
                if (args[i].startsWith("0x")) {
                    targets.add(toAddr(args[i]));
                } else {
                    for (Symbol s : currentProgram.getSymbolTable().getAllSymbols(true)) {
                        if (s.getName(true).equals(args[i])) {
                            targets.add(s.getAddress());
                        }
                    }
                }
                if (targets.isEmpty()) {
                    out.println(args[i] + ": not found");
                }
                for (Address target : targets) {
                    out.println(args[i] + " @ " + target);
                    for (Reference ref : getReferencesTo(target)) {
                        Function f = getFunctionContaining(ref.getFromAddress());
                        out.printf("    from %s  %-12s %s%n", ref.getFromAddress(), ref.getReferenceType(),
                                f == null ? "?" : f.getName(true) + " @ " + f.getEntryPoint());
                    }
                }
            }
        }
    }
}
