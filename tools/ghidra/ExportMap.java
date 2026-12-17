// Exporta el mapa de funciones (y opcionalmente pseudocódigo) a work/ghidra.
// Uso: -postScript ExportMap.java <carpeta_salida> [decomp]
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.io.*;
import java.util.*;

public class ExportMap extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] a = getScriptArgs();
        File out = new File(a.length > 0 ? a[0] : "ghidra_out");
        boolean decomp = a.length > 1 && a[1].equals("decomp");
        out.mkdirs();
        FunctionManager fm = currentProgram.getFunctionManager();
        try (PrintWriter csv = new PrintWriter(new OutputStreamWriter(
                new FileOutputStream(new File(out, "functions.tsv")), "UTF-8"))) {
            csv.println("addr\tsize\tnamespace\tname\tsignature\tthunk");
            for (Function f : fm.getFunctions(true)) {
                csv.println(f.getEntryPoint() + "\t" + f.getBody().getNumAddresses() + "\t"
                    + f.getParentNamespace().getName(true) + "\t" + f.getName() + "\t"
                    + f.getSignature().getPrototypeString().replace('\t', ' ') + "\t" + f.isThunk());
            }
        }
        if (!decomp) return;
        DecompInterface di = new DecompInterface();
        di.openProgram(currentProgram);
        File dir = new File(out, "decomp");
        dir.mkdirs();
        Map<String, PrintWriter> files = new HashMap<>();
        int n = 0, fail = 0;
        for (Function f : fm.getFunctions(true)) {
            if (monitor.isCancelled()) break;
            if (f.isThunk() || f.isExternal()) continue;
            String ns = f.getParentNamespace().getName(true);
            String top = ns.split("::")[0].replaceAll("[^A-Za-z0-9_]", "_");
            if (top.isEmpty() || top.equals("Global")) top = "_global";
            PrintWriter pw = files.get(top);
            if (pw == null) {
                pw = new PrintWriter(new OutputStreamWriter(
                    new FileOutputStream(new File(dir, top + ".c")), "UTF-8"));
                files.put(top, pw);
            }
            DecompileResults r = di.decompileFunction(f, 60, monitor);
            pw.println("// " + f.getEntryPoint() + " " + ns + "::" + f.getName());
            if (r != null && r.decompileCompleted()) pw.println(r.getDecompiledFunction().getC());
            else { pw.println("// DECOMPILE FAILED\n"); fail++; }
            if (++n % 1000 == 0) println("decomp " + n + " (fail " + fail + ")");
        }
        for (PrintWriter pw : files.values()) pw.close();
        println("decomp total " + n + " fail " + fail);
    }
}
