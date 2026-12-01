// For each target address, print every instruction that references it, with its function.
// Usage (headless): -postScript InsnRefs.java OUTFILE ADDR [ADDR...]
// @category OpenApoc-re

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

import java.io.PrintWriter;

public class InsnRefs extends GhidraScript
{
	@Override
	public void run() throws Exception
	{
		String[] args = getScriptArgs();
		PrintWriter out = new PrintWriter(args[0]);
		for (int i = 1; i < args.length; i++)
		{
			Address target = toAddr(args[i]);
			out.println("== " + target);
			ReferenceIterator it = currentProgram.getReferenceManager().getReferencesTo(target);
			while (it.hasNext())
			{
				Reference ref = it.next();
				Address from = ref.getFromAddress();
				Function f = getFunctionContaining(from);
				Instruction insn = getInstructionAt(from);
				out.println("  " + from + "  " + (f == null ? "(none)" : f.getName()) + "  " +
				            ref.getReferenceType() + "  " + (insn == null ? "?" : insn.toString()));
			}
		}
		out.close();
	}
}
