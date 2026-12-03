#pragma once

#include "library/strings.h"
#include <utility>
#include <vector>

namespace OpenApoc
{

// A parsed JSON value (RFC 8259). Objects keep their keys in file order.
class JsonValue
{
  public:
	enum class Type
	{
		Null,
		Bool,
		Number,
		String,
		Array,
		Object
	};

	Type type = Type::Null;
	bool boolean = false;
	double number = 0.0;
	UString string;
	std::vector<JsonValue> array;
	std::vector<std::pair<UString, JsonValue>> object;

	bool isNull() const { return type == Type::Null; }
	bool isBool() const { return type == Type::Bool; }
	bool isNumber() const { return type == Type::Number; }
	bool isString() const { return type == Type::String; }
	bool isArray() const { return type == Type::Array; }
	bool isObject() const { return type == Type::Object; }

	// The member with this key, or null if this is not an object or has no such member
	const JsonValue *find(const UString &key) const;

	// Parses a whole document; on failure returns false and describes the error (with its line)
	static bool parse(const UString &text, JsonValue &out, UString &error);
};

} // namespace OpenApoc
