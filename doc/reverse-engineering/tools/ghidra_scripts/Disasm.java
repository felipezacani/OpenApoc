// Print the instructions in [START, END).
// Usage (headless): -postScript Disasm.java OUTFILE START END [START END ...]
// @category OpenApoc-re

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Instruction;

import java.io.PrintWriter;

public class Disasm extends GhidraScript
{
	@Override
	public void run() throws Exception
	{
		String[] args = getScriptArgs();
		PrintWriter out = new PrintWriter(args[0]);
		for (int i = 1; i + 1 < args.length; i += 2)
		{
			Address end = toAddr(args[i + 1]);
			out.println("== " + args[i] + " .. " + args[i + 1]);
			Instruction insn = getInstructionAt(toAddr(args[i]));
			if (insn == null)
			{
				insn = getInstructionAfter(toAddr(args[i]));
			}
			while (insn != null && insn.getAddress().compareTo(end) < 0)
			{
				out.println("  " + insn.getAddress() + "  " + insn);
				insn = insn.getNext();
			}
		}
		out.close();
	}
}
