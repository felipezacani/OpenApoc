#include "library/json.h"
#include "library/strings_format.h"
#include <cstdlib>

namespace OpenApoc
{

namespace
{

class JsonParser
{
  public:
	JsonParser(const UString &text) : text(text) {}

	bool parseDocument(JsonValue &out)
	{
		skipSpace();
		if (!parseValue(out, 0))
		{
			return false;
		}
		skipSpace();
		if (pos != text.size())
		{
			return fail("unexpected text after the value");
		}
		return true;
	}

	UString error;

  private:
	// Deep enough for any sane config file, shallow enough to never overflow the stack
	static constexpr int MAX_DEPTH = 64;

	const UString &text;
	size_t pos = 0;

	bool fail(const UString &message)
	{
		int line = 1;
		for (size_t i = 0; i < pos && i < text.size(); i++)
		{
			if (text[i] == '\n')
			{
				line++;
			}
		}
		error = format("line {0}: {1}", line, message);
		return false;
	}

	void skipSpace()
	{
		while (pos < text.size() &&
		       (text[pos] == ' ' || text[pos] == '\t' || text[pos] == '\n' || text[pos] == '\r'))
		{
			pos++;
		}
	}

	bool consume(const char *word)
	{
		size_t i = 0;
		while (word[i] != 0)
		{
			if (pos + i >= text.size() || text[pos + i] != word[i])
			{
				return false;
			}
			i++;
		}
		pos += i;
		return true;
	}

	bool parseValue(JsonValue &out, int depth)
	{
		if (depth > MAX_DEPTH)
		{
			return fail("nested too deeply");
		}
		if (pos >= text.size())
		{
			return fail("unexpected end of file");
		}
		const char c = text[pos];
		if (c == '{')
		{
			return parseObject(out, depth);
		}
		if (c == '[')
		{
			return parseArray(out, depth);
		}
		if (c == '"')
		{
			out.type = JsonValue::Type::String;
			return parseString(out.string);
		}
		if (c == '-' || (c >= '0' && c <= '9'))
		{
			return parseNumber(out);
		}
		if (consume("true"))
		{
			out.type = JsonValue::Type::Bool;
			out.boolean = true;
			return true;
		}
		if (consume("false"))
		{
			out.type = JsonValue::Type::Bool;
			out.boolean = false;
			return true;
		}
		if (consume("null"))
		{
			out.type = JsonValue::Type::Null;
			return true;
		}
		return fail(format("unexpected character '{0}'", c));
	}

	bool parseObject(JsonValue &out, int depth)
	{
		out.type = JsonValue::Type::Object;
		pos++; // '{'
		skipSpace();
		if (pos < text.size() && text[pos] == '}')
		{
			pos++;
			return true;
		}
		while (true)
		{
			skipSpace();
			if (pos >= text.size() || text[pos] != '"')
			{
				return fail("expected a key string");
			}
			UString key;
			if (!parseString(key))
			{
				return false;
			}
			skipSpace();
			if (pos >= text.size() || text[pos] != ':')
			{
				return fail("expected ':' after a key");
			}
			pos++;
			skipSpace();
			JsonValue value;
			if (!parseValue(value, depth + 1))
			{
				return false;
			}
			out.object.emplace_back(std::move(key), std::move(value));
			skipSpace();
			if (pos < text.size() && text[pos] == ',')
			{
				pos++;
				continue;
			}
			if (pos < text.size() && text[pos] == '}')
			{
				pos++;
				return true;
			}
			return fail("expected ',' or '}' in an object");
		}
	}

	bool parseArray(JsonValue &out, int depth)
	{
		out.type = JsonValue::Type::Array;
		pos++; // '['
		skipSpace();
		if (pos < text.size() && text[pos] == ']')
		{
			pos++;
			return true;
		}
		while (true)
		{
			skipSpace();
			JsonValue value;
			if (!parseValue(value, depth + 1))
			{
				return false;
			}
			out.array.push_back(std::move(value));
			skipSpace();
			if (pos < text.size() && text[pos] == ',')
			{
				pos++;
				continue;
			}
			if (pos < text.size() && text[pos] == ']')
			{
				pos++;
				return true;
			}
			return fail("expected ',' or ']' in an array");
		}
	}

	bool parseHex4(unsigned &value)
	{
		if (pos + 4 > text.size())
		{
			return fail("truncated \\u escape");
		}
		value = 0;
		for (int i = 0; i < 4; i++)
		{
			const char h = text[pos++];
			value <<= 4;
			if (h >= '0' && h <= '9')
				value |= h - '0';
			else if (h >= 'a' && h <= 'f')
				value |= h - 'a' + 10;
			else if (h >= 'A' && h <= 'F')
				value |= h - 'A' + 10;
			else
				return fail("bad \\u escape");
		}
		return true;
	}

	static void appendUtf8(UString &out, unsigned cp)
	{
		if (cp < 0x80)
		{
			out += (char)cp;
		}
		else if (cp < 0x800)
		{
			out += (char)(0xC0 | (cp >> 6));
			out += (char)(0x80 | (cp & 0x3F));
		}
		else if (cp < 0x10000)
		{
			out += (char)(0xE0 | (cp >> 12));
			out += (char)(0x80 | ((cp >> 6) & 0x3F));
			out += (char)(0x80 | (cp & 0x3F));
		}
		else
		{
			out += (char)(0xF0 | (cp >> 18));
			out += (char)(0x80 | ((cp >> 12) & 0x3F));
			out += (char)(0x80 | ((cp >> 6) & 0x3F));
			out += (char)(0x80 | (cp & 0x3F));
		}
	}

	bool parseString(UString &out)
	{
		pos++; // '"'
		while (true)
		{
			if (pos >= text.size())
			{
				return fail("unterminated string");
			}
			const char c = text[pos++];
			if (c == '"')
			{
				return true;
			}
			if ((unsigned char)c < 0x20)
			{
				return fail("control character in a string");
			}
			if (c != '\\')
			{
				out += c;
				continue;
			}
			if (pos >= text.size())
			{
				return fail("unterminated string");
			}
			const char e = text[pos++];
			switch (e)
			{
				case '"':
				case '\\':
				case '/':
					out += e;
					break;
				case 'b':
					out += '\b';
					break;
				case 'f':
					out += '\f';
					break;
				case 'n':
					out += '\n';
					break;
				case 'r':
					out += '\r';
					break;
				case 't':
					out += '\t';
					break;
				case 'u':
				{
					unsigned cp;
					if (!parseHex4(cp))
					{
						return false;
					}
					// A surrogate pair encodes one code point above 0xFFFF
					if (cp >= 0xD800 && cp < 0xDC00 && consume("\\u"))
					{
						unsigned low;
						if (!parseHex4(low))
						{
							return false;
						}
						if (low < 0xDC00 || low >= 0xE000)
						{
							return fail("bad surrogate pair");
						}
						cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
					}
					appendUtf8(out, cp);
					break;
				}
				default:
					return fail(format("bad escape '\\{0}'", e));
			}
		}
	}

	bool parseNumber(JsonValue &out)
	{
		const size_t start = pos;
		if (text[pos] == '-')
		{
			pos++;
		}
		auto digits = [this]()
		{
			const size_t first = pos;
			while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9')
			{
				pos++;
			}
			return pos > first;
		};
		if (!digits())
		{
			return fail("bad number");
		}
		if (pos < text.size() && text[pos] == '.')
		{
			pos++;
			if (!digits())
			{
				return fail("bad number");
			}
		}
		if (pos < text.size() && (text[pos] == 'e' || text[pos] == 'E'))
		{
			pos++;
			if (pos < text.size() && (text[pos] == '+' || text[pos] == '-'))
			{
				pos++;
			}
			if (!digits())
			{
				return fail("bad number");
			}
		}
		out.type = JsonValue::Type::Number;
		out.number = std::strtod(text.substr(start, pos - start).c_str(), nullptr);
		return true;
	}
};

} // namespace

const JsonValue *JsonValue::find(const UString &key) const
{
	for (auto &member : object)
	{
		if (member.first == key)
		{
			return &member.second;
		}
	}
	return nullptr;
}

bool JsonValue::parse(const UString &text, JsonValue &out, UString &error)
{
	JsonParser parser(text);
	out = JsonValue();
	if (!parser.parseDocument(out))
	{
		error = parser.error;
		return false;
	}
	return true;
}

} // namespace OpenApoc
