// Points the PDB Universal analyzer at a given PDB before auto-analysis.
//
// Ghidra on macOS does not find acs.pdb beside acs.exe by itself ("failed to
// locate PDB file in configured locations"), so the import runs this as a
// pre-script:
//
//   analyzeHeadless ghidra_projects acs -import "Game Files/acs.exe" -overwrite \
//     -scriptPath tools/ghidra_scripts -preScript SetPdb.java "Game Files/acs.pdb"
//
// @category OpenAsetto

import ghidra.app.plugin.core.analysis.PdbUniversalAnalyzer;
import ghidra.app.script.GhidraScript;

import java.io.File;

public class SetPdb extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length != 1) {
            printerr("needed: <path to .pdb>");
            return;
        }
        File pdb = new File(args[0]).getAbsoluteFile();
        if (!pdb.isFile()) {
            printerr("no such file: " + pdb);
            return;
        }
        PdbUniversalAnalyzer.setPdbFileOption(currentProgram, pdb);
        println("PDB set: " + pdb);
    }
}
