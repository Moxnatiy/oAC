// For each defined string containing a substring: its address, its text, and
// every function that references it. String → code, in one headless run.
//
//   analyzeHeadless ghidra_projects acs -process acs.exe -noanalysis -readOnly \
//     -scriptPath tools/ghidra_scripts -postScript StringRefs.java out.txt "data.acd" "WAS LATE"
//
// Matches ASCII and UTF-16 strings alike (Ghidra's defined string data).
//
// @category OpenAsetto

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.DataIterator;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;

import java.io.PrintWriter;

public class StringRefs extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 2) {
            printerr("needed: <output file> <substring> [more substrings...]");
            return;
        }
        int found = 0;
        try (PrintWriter out = new PrintWriter(args[0], "UTF-8")) {
            DataIterator it = currentProgram.getListing().getDefinedData(true);
            while (it.hasNext() && !monitor.isCancelled()) {
                Data data = it.next();
                if (!data.hasStringValue()) {
                    continue;
                }
                Object value = data.getValue();
                String text = value == null ? "" : value.toString();
                boolean matches = false;
                for (int i = 1; i < args.length; ++i) {
                    if (text.contains(args[i])) {
                        matches = true;
                        break;
                    }
                }
                if (!matches) {
                    continue;
                }
                ++found;
                out.printf("%s  %s%n", data.getAddress(), text.replace("\n", "\\n"));
                for (Reference ref : getReferencesTo(data.getAddress())) {
                    Function f = getFunctionContaining(ref.getFromAddress());
                    out.printf("    from %s  %s%n", ref.getFromAddress(), f == null ? "?" : f.getName(true));
                }
            }
        }
        println("strings found: " + found);
    }
}
