// What the given functions call: every direct CALL / JMP-to-function target
// (with its name) and every indirect call (the instruction text: a vtable
// slot or a function pointer, for the caller to resolve).
//
//   analyzeHeadless ghidra_projects acs -process acs.exe -noanalysis -readOnly \
//     -scriptPath tools/ghidra_scripts -postScript Callees.java out.txt 0x140241880 @addresses.txt
//
// Arguments after the output file: function addresses (0x…, any address
// inside the function) or @<file> with one address per line (the first
// 0x14… token on each line). Output, per function:
//   F <entry> <name>
//     C <call site> <target entry> <target name>
//     I <call site> <instruction>
//
// @category OpenAsetto

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.symbol.FlowType;
import ghidra.program.model.symbol.Reference;

import java.io.PrintWriter;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.LinkedHashSet;
import java.util.Set;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

public class Callees extends GhidraScript {

    private static final Pattern VA = Pattern.compile("0x14[0-9a-fA-F]{7}");

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 2) {
            printerr("needed: <output file> <address | @file> [more...]");
            return;
        }
        Set<Address> wanted = new LinkedHashSet<>();
        for (int i = 1; i < args.length; ++i) {
            if (args[i].startsWith("@")) {
                for (String line : Files.readAllLines(Paths.get(args[i].substring(1)))) {
                    Matcher m = VA.matcher(line);
                    if (m.find()) wanted.add(toAddr(m.group()));
                }
            } else {
                wanted.add(toAddr(args[i]));
            }
        }
        Set<Function> done = new LinkedHashSet<>();
        try (PrintWriter out = new PrintWriter(args[0], "UTF-8")) {
            for (Address a : wanted) {
                Function f = getFunctionContaining(a);
                if (f == null) {
                    out.println("? " + a + " no function");
                    continue;
                }
                if (!done.add(f)) continue;
                out.println("F " + f.getEntryPoint() + " " + f.getName(true));
                InstructionIterator it = currentProgram.getListing().getInstructions(f.getBody(), true);
                while (it.hasNext()) {
                    Instruction ins = it.next();
                    FlowType ft = ins.getFlowType();
                    if (!ft.isCall() && !(ft.isJump() && ft.isUnConditional())) continue;
                    boolean any = false;
                    for (Reference r : ins.getReferencesFrom()) {
                        if (!r.getReferenceType().isFlow()) continue;
                        Function t = getFunctionAt(r.getToAddress());
                        if (t == null || t.equals(f)) continue;
                        out.println("  C " + ins.getAddress() + " " + t.getEntryPoint() + " " + t.getName(true));
                        any = true;
                    }
                    if (!any && ft.isCall()) {
                        out.println("  I " + ins.getAddress() + " " + ins);
                    }
                }
            }
        }
    }
}
