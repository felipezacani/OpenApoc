// Print every instruction whose text matches a regex, with its function.
// Usage (headless): -postScript FindInsn.java OUTFILE REGEX
// @category OpenApoc-re

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;

import java.io.PrintWriter;
import java.util.regex.Pattern;

public class FindInsn extends GhidraScript
{
	@Override
	public void run() throws Exception
	{
		String[] args = getScriptArgs();
		PrintWriter out = new PrintWriter(args[0]);
		Pattern p = Pattern.compile(args[1]);
		InstructionIterator it = currentProgram.getListing().getInstructions(true);
		while (it.hasNext())
		{
			Instruction insn = it.next();
			String text = insn.toString();
			if (p.matcher(text).find())
			{
				Function f = getFunctionContaining(insn.getAddress());
				out.println(insn.getAddress() + "  " + (f == null ? "(none)" : f.getName()) +
				            "  " + text);
			}
		}
		out.close();
	}
}
