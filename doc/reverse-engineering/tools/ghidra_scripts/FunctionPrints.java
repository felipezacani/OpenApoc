// For every function, print its entry, instruction count and a fingerprint of its instructions in
// which addresses inside the code object are masked, so the same function in two builds whose code
// has moved gets the same fingerprint. With "full" as a second argument, also print each normalised
// instruction (for diffing one function across builds).
// Usage (headless): -postScript FunctionPrints.java OUTFILE [full]
// @category OpenApoc-re

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;

import java.io.PrintWriter;
import java.security.MessageDigest;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

public class FunctionPrints extends GhidraScript
{
	// Hex numbers that fall inside the code object (0x10000..0xcffff) are code addresses
	private static final Pattern HEX = Pattern.compile("0x([0-9a-fA-F]+)");

	private static String normalise(String insn)
	{
		Matcher m = HEX.matcher(insn);
		StringBuffer sb = new StringBuffer();
		while (m.find())
		{
			long v = Long.parseLong(m.group(1), 16);
			m.appendReplacement(sb, (v >= 0x10000 && v < 0xd0000) ? "CODE" : m.group(0));
		}
		m.appendTail(sb);
		return sb.toString();
	}

	@Override
	public void run() throws Exception
	{
		String[] args = getScriptArgs();
		boolean full = args.length > 1 && args[1].equals("full");
		PrintWriter out = new PrintWriter(args[0]);
		FunctionIterator fit = currentProgram.getFunctionManager().getFunctions(true);
		while (fit.hasNext())
		{
			Function f = fit.next();
			MessageDigest md = MessageDigest.getInstance("SHA-1");
			StringBuilder body = new StringBuilder();
			int count = 0;
			InstructionIterator it = currentProgram.getListing().getInstructions(f.getBody(), true);
			while (it.hasNext())
			{
				Instruction insn = it.next();
				String n = normalise(insn.toString());
				md.update(n.getBytes("UTF-8"));
				md.update((byte)'\n');
				if (full)
				{
					body.append("    ").append(n).append('\n');
				}
				count++;
			}
			StringBuilder hex = new StringBuilder();
			for (byte b : md.digest())
			{
				hex.append(String.format("%02x", b));
			}
			out.println(f.getEntryPoint() + " " + count + " " + hex);
			if (full)
			{
				out.print(body);
			}
		}
		out.close();
	}
}
