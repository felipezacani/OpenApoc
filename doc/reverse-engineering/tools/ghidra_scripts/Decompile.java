// Decompile the functions at the given addresses and print the C to stdout.
// Usage (headless): -postScript Decompile.java OUTFILE 0x000B2E80 0x000156A0 ...
// @category OpenApoc-re

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;

import java.io.PrintWriter;

public class Decompile extends GhidraScript
{
	@Override
	public void run() throws Exception
	{
		DecompInterface decomp = new DecompInterface();
		decomp.openProgram(currentProgram);
		String[] args = getScriptArgs();
		PrintWriter out = new PrintWriter(args[0]);
		for (int i = 1; i < args.length; i++)
		{
			String arg = args[i];
			Address addr = toAddr(arg);
			Function f = getFunctionContaining(addr);
			if (f == null)
			{
				disassemble(addr);
				f = createFunction(addr, null);
			}
			if (f == null)
			{
				out.println("// no function at " + arg);
				continue;
			}
			DecompileResults res = decomp.decompileFunction(f, 120, monitor);
			out.println("// ===== " + f.getName() + " @ " + f.getEntryPoint() + " =====");
			if (res.decompileCompleted())
			{
				out.println(res.getDecompiledFunction().getC());
			}
			else
			{
				out.println("// decompile failed: " + res.getErrorMessage());
			}
		}
		out.close();
		decomp.dispose();
	}
}
