// Every instruction whose text contains one of the given substrings (a field
// offset such as "+ 0x178]"), with its containing function: who reads or
// writes a field the decompiler cannot name. Narrow it with a mnemonic
// prefix: "MOVSS:+ 0x12c]" matches only MOVSS instructions.
//
//   analyzeHeadless ghidra_projects acs -process acs.exe -noanalysis -readOnly \
//     -scriptPath tools/ghidra_scripts -postScript FindOperand.java out.txt "+ 0x178]" "MOVSS:+ 0x12c]"
//
// @category OpenAsetto

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;

import java.io.PrintWriter;

public class FindOperand extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 2) {
            printerr("needed: <output file> <[MNEMONIC:]substring> [more...]");
            return;
        }
        try (PrintWriter out = new PrintWriter(args[0], "UTF-8")) {
            InstructionIterator it = currentProgram.getListing().getInstructions(true);
            while (it.hasNext() && !monitor.isCancelled()) {
                Instruction ins = it.next();
                String text = ins.toString();
                for (int i = 1; i < args.length; ++i) {
                    String pattern = args[i];
                    String mnemonic = null;
                    int colon = pattern.indexOf(':');
                    if (colon > 0) {
                        mnemonic = pattern.substring(0, colon);
                        pattern = pattern.substring(colon + 1);
                    }
                    if (mnemonic != null && !ins.getMnemonicString().equalsIgnoreCase(mnemonic)) continue;
                    if (!text.contains(pattern)) continue;
                    Function f = getFunctionContaining(ins.getAddress());
                    out.printf("%s  %-40s  %s%n", ins.getAddress(), text, f != null ? f.getName(true) : "?");
                    break;
                }
            }
        }
    }
}
