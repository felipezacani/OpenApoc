// List the functions that reference any address in [START, START+LENGTH).
// Usage (headless): -postScript RangeXrefs.java OUTFILE START LENGTH
// @category OpenApoc-re

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

import java.io.PrintWriter;
import java.util.Map;
import java.util.TreeMap;

public class RangeXrefs extends GhidraScript
{
	@Override
	public void run() throws Exception
	{
		String[] args = getScriptArgs();
		PrintWriter out = new PrintWriter(args[0]);
		Address start = toAddr(args[1]);
		long length = Long.decode(args[2]);
		Map<String, Integer> counts = new TreeMap<>();
		Map<String, String> fields = new TreeMap<>();
		for (long off = 0; off < length; off++)
		{
			Address target = start.add(off);
			ReferenceIterator it = currentProgram.getReferenceManager().getReferencesTo(target);
			while (it.hasNext())
			{
				Reference ref = it.next();
				Function f = getFunctionContaining(ref.getFromAddress());
				String key = f == null ? "(none) " + ref.getFromAddress()
				                       : f.getEntryPoint() + " " + f.getName();
				counts.merge(key, 1, Integer::sum);
				fields.merge(key, String.format("+0x%x", off),
				             (a, b) -> a.contains(b) ? a : a + " " + b);
			}
		}
		for (Map.Entry<String, Integer> e : counts.entrySet())
		{
			out.println(e.getKey() + "  refs=" + e.getValue() + "  offsets: " + fields.get(e.getKey()));
		}
		out.close();
	}
}
