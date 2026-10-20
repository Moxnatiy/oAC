// Writes the instructions of the functions whose name contains a substring to
// a file: address, bytes, mnemonic and operands, with Ghidra's labels. For the
// questions the decompiler hides — which field an instruction writes, which
// immediate a constant comes from.
//
//   analyzeHeadless ghidra_projects acs -process acs.exe -noanalysis -readOnly \
//     -scriptPath tools/ghidra_scripts -postScript DisassembleByName.java \
//     out.asm "KN5IO::loadBinaryV2"
//
// Unwind funclets (names containing "dtor$") are skipped.
//
// @category OpenAsetto

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSetView;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.symbol.Symbol;

import java.io.PrintWriter;

public class DisassembleByName extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 2) {
            printerr("needed: <output file> <name substring> [more substrings...]");
            return;
        }
        int written = 0;
        try (PrintWriter out = new PrintWriter(args[0], "UTF-8")) {
            FunctionIterator functions = currentProgram.getFunctionManager().getFunctions(true);
            while (functions.hasNext() && !monitor.isCancelled()) {
                Function function = functions.next();
                String name = function.getName(true);
                if (name.contains("dtor$")) {
                    continue;
                }
                boolean matches = false;
                for (int i = 1; i < args.length; ++i) {
                    if (name.contains(args[i])) {
                        matches = true;
                        break;
                    }
                }
                if (!matches) {
                    continue;
                }
                out.println("// ==== " + name + " @ " + function.getEntryPoint() + " ====");
                AddressSetView body = function.getBody();
                InstructionIterator it = currentProgram.getListing().getInstructions(body, true);
                while (it.hasNext()) {
                    Instruction insn = it.next();
                    Symbol label = getSymbolAt(insn.getAddress());
                    if (label != null && !insn.getAddress().equals(function.getEntryPoint())) {
                        out.println(label.getName() + ":");
                    }
                    StringBuilder bytes = new StringBuilder();
                    for (byte b : insn.getBytes()) {
                        bytes.append(String.format("%02x", b & 0xff));
                    }
                    // Name the targets of calls and jumps, so the order of calls
                    // reads straight off the listing.
                    StringBuilder targets = new StringBuilder();
                    if (insn.getFlowType().isCall() || insn.getFlowType().isJump()) {
                        for (Address to : insn.getFlows()) {
                            Function callee = getFunctionAt(to);
                            if (callee != null) {
                                targets.append("  ; ").append(callee.getName(true));
                            }
                        }
                    }
                    out.printf("  %s  %-24s %s%s%n", insn.getAddress(), bytes, insn.toString(), targets);
                }
                out.println();
                ++written;
            }
        }
        println("functions written: " + written);
    }
}
