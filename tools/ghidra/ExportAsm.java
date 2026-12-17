// Exporta el ensamblador de las funciones pedidas (con los desplazamientos que el pseudocódigo pierde en _padding_).
// Uso: -postScript ExportAsm.java <salida.txt> <Clase::funcion> [...]   (se puede poner solo la clase: Rat::)
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
import java.io.*;

public class ExportAsm extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] a = getScriptArgs();
        try (PrintWriter pw = new PrintWriter(new OutputStreamWriter(new FileOutputStream(a[0]), "UTF-8"))) {
            for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
                String full = f.getParentNamespace().getName(true) + "::" + f.getName();
                boolean want = false;
                for (int i = 1; i < a.length; i++)
                    if (a[i].endsWith("::") ? full.startsWith(a[i]) && full.indexOf("::", a[i].length()) < 0 : full.equals(a[i])) want = true;
                if (!want || f.isThunk()) continue;
                pw.println("// " + f.getEntryPoint() + " " + full);
                for (Instruction ins : currentProgram.getListing().getInstructions(f.getBody(), true))
                    pw.println("  " + ins.getAddress() + "  " + ins.toString());
            }
        }
    }
}
