#include "library/strings.h"
#include "library/strings_format.h"
#include <cctype>

namespace OpenApoc
{

// The game is English-only, strings are not translated
UString tr(const UString &str) { return str; }

static bool isValidCodepoint(const char32_t codepoint)
{
	// Surrogates are only valid in UTF-16
	return codepoint <= 0x10FFFF && (codepoint < 0xD800 || codepoint > 0xDFFF);
}

// Invalid UTF-8 sequences are skipped
U32String to_u32string(const UStringView str)
{
	U32String result;
	result.reserve(str.size());
	size_t i = 0;
	while (i < str.size())
	{
		const auto lead = static_cast<unsigned char>(str[i]);
		char32_t codepoint;
		size_t length;
		char32_t minCodepoint;
		if (lead < 0x80)
		{
			result.push_back(lead);
			i++;
			continue;
		}
		else if ((lead & 0xE0) == 0xC0)
		{
			codepoint = lead & 0x1F;
			length = 2;
			minCodepoint = 0x80;
		}
		else if ((lead & 0xF0) == 0xE0)
		{
			codepoint = lead & 0x0F;
			length = 3;
			minCodepoint = 0x800;
		}
		else if ((lead & 0xF8) == 0xF0)
		{
			codepoint = lead & 0x07;
			length = 4;
			minCodepoint = 0x10000;
		}
		else
		{
			// Stray continuation byte or invalid lead byte
			i++;
			continue;
		}

		bool valid = i + length <= str.size();
		for (size_t j = 1; valid && j < length; j++)
		{
			const auto byte = static_cast<unsigned char>(str[i + j]);
			if ((byte & 0xC0) != 0x80)
			{
				valid = false;
				break;
			}
			codepoint = (codepoint << 6) | (byte & 0x3F);
		}
		// Reject overlong encodings as well as out of range codepoints
		if (!valid || codepoint < minCodepoint || !isValidCodepoint(codepoint))
		{
			i++;
			continue;
		}
		result.push_back(codepoint);
		i += length;
	}
	return result;
}

// Invalid codepoints are skipped
UString to_ustring(const std::u32string_view str)
{
	UString result;
	result.reserve(str.size());
	for (const char32_t codepoint : str)
	{
		if (!isValidCodepoint(codepoint))
		{
			continue;
		}
		if (codepoint < 0x80)
		{
			result.push_back(static_cast<char>(codepoint));
		}
		else if (codepoint < 0x800)
		{
			result.push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
			result.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
		}
		else if (codepoint < 0x10000)
		{
			result.push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
			result.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
			result.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
		}
		else
		{
			result.push_back(static_cast<char>(0xF0 | (codepoint >> 18)));
			result.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F)));
			result.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
			result.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
		}
	}
	return result;
}

char32_t to_char32(const char c)
{
	// All the codepoints <=127 are the same as ascii
	return static_cast<char32_t>(c);
}

UString to_upper(const UStringView str)
{
	/* Only change the case on ascii range characters (codepoint <=0x7f)
	 * As we know the top bit is set for any bytes outside this range no matter the position in the
	 * utf8 stream, we can cheat a bit here */
	auto upper_string = UString(str);
	for (size_t i = 0; i < upper_string.length(); i++)
	{
		if ((upper_string[i] & 0b10000000) == 0)
			upper_string[i] = toupper(upper_string[i]);
	}
	return upper_string;
}

UString to_lower(const UStringView str)
{
	/* Only change the case on ascii range characters (codepoint <=0x7f)
	 * As we know the top bit is set for any bytes outside this range no matter the position in the
	 * utf8 stream, we can cheat a bit here */
	auto lower_string = UString(str);
	for (size_t i = 0; i < lower_string.length(); i++)
	{
		if ((lower_string[i] & 0b10000000) == 0)
			lower_string[i] = tolower(lower_string[i]);
	}
	return lower_string;
}

bool ends_with(const UStringView str, const UStringView ending)
{
	return str.size() >= ending.size() &&
	       str.compare(str.size() - ending.size(), ending.size(), ending) == 0;
}

UString remove(const UStringView str, size_t offset, size_t count)
{
	auto u32str = to_u32string(str);

	u32str.erase(offset, count);

	return to_ustring(u32str);
}

U32String remove(const U32StringView str, size_t offset, size_t count)
{
	auto str_copy = U32String(str);
	return str_copy.erase(offset, count);
}

std::vector<UString> split(const UStringView str, const UStringView delims)
{
	// FIXME: Probably won't work if any of 'delims' is outside the ASCII range
	std::vector<UString> strings;
	size_t pos = 0;
	size_t prev = pos;
	while ((pos = str.find_first_of(delims, prev)) != std::string::npos)
	{
		if (pos > prev)
			strings.push_back(UString(str.substr(prev, pos - prev)));
		prev = pos + 1;
	}
	strings.push_back(UString(str.substr(prev, pos)));
	return strings;
}

UString insert_codepoints(const UStringView str, size_t offset, const UStringView insert)
{
	auto u32str = to_u32string(str);
	auto u32insert = to_u32string(insert);
	u32str.insert(offset, u32insert);
	return to_ustring(u32str);
}

int Strings::toInteger(const UStringView s)
{
	auto u8str = UString(s);
	return static_cast<int>(strtol(u8str.c_str(), NULL, 0));
}

float Strings::toFloat(const UStringView s)
{
	auto u8str = UString(s);
	return static_cast<float>(strtod(u8str.c_str(), NULL));
}

uint8_t Strings::toU8(const UStringView s) { return static_cast<uint8_t>(toInteger(s)); }

bool Strings::isInteger(const UStringView s)
{
	auto u8str = UString(s);
	char *endpos;
	std::ignore = strtol(u8str.c_str(), &endpos, 0);
	return (endpos != u8str.c_str());
}

bool Strings::isFloat(const UStringView s)
{
	auto u8str = UString(s);
	char *endpos;
	std::ignore = strtod(u8str.c_str(), &endpos);
	return (endpos != u8str.c_str());
}

UString Strings::fromInteger(int i) { return format("{0}", i); }

UString Strings::fromFloat(float f) { return format("{0}", f); }

bool Strings::isWhiteSpace(char32_t c)
{
	// FIXME: Only works on ASCII whitespace
	return isspace(c) != 0;
}

UString Strings::fromU64(uint64_t i) { return format("{0}", i); }

UString Strings::formatTextAsCurrency(const UString &Text)
{
	if (Text.empty())
	{
		return Text;
	}

	size_t integerStart = 0;
	if (Text[integerStart] == '-')
	{
		integerStart++;
		if (integerStart == Text.length())
		{
			return Text;
		}
	}

	const auto decimalPoint = Text.find('.', integerStart);
	if (decimalPoint != UString::npos && Text.find('.', decimalPoint + 1) != UString::npos)
	{
		return Text;
	}

	const auto integerEnd = decimalPoint == UString::npos ? Text.length() : decimalPoint;
	UString digits;
	digits.reserve(integerEnd - integerStart);

	for (auto i = integerStart; i < integerEnd; i++)
	{
		const auto ch = Text[i];
		if (ch == ',')
		{
			continue;
		}
		if (!std::isdigit(static_cast<unsigned char>(ch)))
		{
			return Text;
		}
		digits.push_back(ch);
	}

	if (digits.empty())
	{
		return Text;
	}

	if (decimalPoint != UString::npos)
	{
		for (auto i = decimalPoint + 1; i < Text.length(); i++)
		{
			if (!std::isdigit(static_cast<unsigned char>(Text[i])))
			{
				return Text;
			}
		}
	}

	UString formattedText;
	formattedText.reserve(Text.length() + digits.length() / 3);
	if (integerStart == 1)
	{
		formattedText.push_back('-');
	}

	const auto firstGroupSize = digits.length() % 3 == 0 ? 3 : digits.length() % 3;
	for (size_t i = 0; i < digits.length(); i++)
	{
		if (i != 0 &&
		    (i == firstGroupSize || (i > firstGroupSize && (i - firstGroupSize) % 3 == 0)))
		{
			formattedText.push_back(',');
		}
		formattedText.push_back(digits[i]);
	}

	if (decimalPoint != UString::npos)
	{
		formattedText.append(Text.substr(decimalPoint));
	}

	return formattedText;
}

}; // namespace OpenApoc
