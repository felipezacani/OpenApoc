// Compares two folders of renderer pictures, as written by test_render_conformance (and later the
// scene suite): a reference folder and a folder to check.
//
//   test_render_compare <reference dir> <checked dir> [--allow <file> --pair <name>]
//
// The reference folder's cases.txt lists each case with its allowed difference (largest channel
// difference, number of pixels allowed over it). Every case must exist in both folders and be
// within its allowance. For each case that differs at all, diff_<case>.png is written into the
// checked folder: differing pixels in red, the rest dimmed.
//
// --allow names a file of known differences between two renderers, one per line:
//   <pair> <case> <reason...>
// Lines whose pair equals a --pair (it can be given more than once) are reported, but do not fail
// the comparison. Lines starting
// with # are comments.
//
// --ignore-alpha compares colour only. Use it for whole frames read from the default surface:
// the window shows colour, so its alpha is never seen (renderers leave different alpha there).

#include "dependencies/lodepng/lodepng.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{

struct Picture
{
	std::vector<unsigned char> rgba;
	unsigned width = 0, height = 0;
};

bool load(const std::string &path, Picture &p)
{
	return lodepng::decode(p.rgba, p.width, p.height, path) == 0;
}

struct Allowance
{
	int maxChannelDelta = 0;
	int maxPixels = 0;
};

} // anonymous namespace

int main(int argc, char **argv)
{
	std::vector<std::string> positional;
	std::string allowFile;
	std::set<std::string> pairs;
	bool ignoreAlpha = false;
	for (int i = 1; i < argc; i++)
	{
		std::string a = argv[i];
		if (a == "--allow" && i + 1 < argc)
			allowFile = argv[++i];
		else if (a == "--pair" && i + 1 < argc)
			pairs.insert(argv[++i]);
		else if (a == "--ignore-alpha")
			ignoreAlpha = true;
		else
			positional.push_back(a);
	}
	if (positional.size() != 2)
	{
		std::cerr << "usage: test_render_compare <reference dir> <checked dir> [--allow <file> "
		             "--pair <name>] [--ignore-alpha]\n";
		return EXIT_FAILURE;
	}
	const std::string refDir = positional[0], testDir = positional[1];

	std::vector<std::pair<std::string, Allowance>> cases;
	{
		std::ifstream manifest(refDir + "/cases.txt");
		if (!manifest)
		{
			std::cerr << "No cases.txt in \"" << refDir << "\"\n";
			return EXIT_FAILURE;
		}
		std::string line;
		while (std::getline(manifest, line))
		{
			if (line.empty() || line[0] == '#')
				continue;
			std::istringstream in(line);
			std::string name;
			Allowance a;
			in >> name >> a.maxChannelDelta >> a.maxPixels;
			cases.push_back({name, a});
		}
	}
	std::map<std::string, std::string> known;
	if (!allowFile.empty())
	{
		std::ifstream allow(allowFile);
		if (!allow)
		{
			std::cerr << "Cannot read \"" << allowFile << "\"\n";
			return EXIT_FAILURE;
		}
		std::string line;
		while (std::getline(allow, line))
		{
			if (line.empty() || line[0] == '#')
				continue;
			std::istringstream in(line);
			std::string p, name, reason;
			in >> p >> name;
			std::getline(in, reason);
			if (pairs.count(p))
				known[name] += known[name].empty() ? reason : ";" + reason;
		}
	}

	int failed = 0, knownDiffering = 0;
	std::set<std::string> knownSeen;
	std::printf("%-32s %8s %8s  %s\n", "case", "max diff", "pixels", "result");
	for (auto &[name, allowance] : cases)
	{
		Picture ref, test;
		if (!load(refDir + "/" + name + ".png", ref))
		{
			std::printf("%-32s %8s %8s  FAIL (no reference picture)\n", name.c_str(), "-", "-");
			failed++;
			continue;
		}
		if (!load(testDir + "/" + name + ".png", test))
		{
			std::printf("%-32s %8s %8s  FAIL (no picture)\n", name.c_str(), "-", "-");
			failed++;
			continue;
		}
		if (ref.width != test.width || ref.height != test.height)
		{
			std::printf("%-32s %8s %8s  FAIL (size %ux%u, reference %ux%u)\n", name.c_str(), "-",
			            "-", test.width, test.height, ref.width, ref.height);
			failed++;
			continue;
		}
		int maxDelta = 0, differing = 0, over = 0;
		std::vector<unsigned char> diff(ref.rgba.size());
		for (size_t px = 0; px < ref.rgba.size(); px += 4)
		{
			int d = 0;
			for (int ch = 0; ch < (ignoreAlpha ? 3 : 4); ch++)
				d = std::max(d, std::abs(int(ref.rgba[px + ch]) - int(test.rgba[px + ch])));
			maxDelta = std::max(maxDelta, d);
			if (d > 0)
				differing++;
			if (d > allowance.maxChannelDelta)
				over++;
			if (d > 0)
			{
				diff[px] = 255;
				diff[px + 1] = diff[px + 2] = 0;
			}
			else
			{
				diff[px] = diff[px + 1] = diff[px + 2] = ref.rgba[px + 1] / 4;
			}
			diff[px + 3] = 255;
		}
		if (differing)
			lodepng::encode(testDir + "/diff_" + name + ".png", diff, ref.width, ref.height);
		const bool ok = over <= allowance.maxPixels;
		std::string result = ok ? (differing ? "ok (within allowance)" : "ok") : "FAIL";
		if (!ok && known.count(name))
		{
			result = "known difference:" + known[name];
			knownDiffering++;
			knownSeen.insert(name);
		}
		else if (!ok)
		{
			failed++;
		}
		std::printf("%-32s %8d %8d  %s\n", name.c_str(), maxDelta, differing, result.c_str());
	}
	for (auto &[name, reason] : known)
	{
		// The list also holds cases of other suites
		const bool compared = std::any_of(cases.begin(), cases.end(), [&name = name](const auto &c)
		                                  { return c.first == name; });
		if (compared && !knownSeen.count(name))
			std::printf(
			    "note: known difference \"%s\" no longer differs; remove it from the list\n",
			    name.c_str());
	}
	std::printf("%zu cases, %d failed, %d known differences\n", cases.size(), failed,
	            knownDiffering);
	return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
