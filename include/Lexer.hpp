#pragma once

#include <string>
#include <unordered_map>
#include <vector>

using Env = std::unordered_map<std::string, std::string>;

struct Token
{
	enum class Type
	{
		WHITESPACE = 'W',
		STRING = 'S',
		INPUT_REDIRECT = '<',
		OUTPUT_REDIRECT = '>',
		PIPE = '|',
		OR = 'O',
		AND = 'A',
		SEMICOLON = ';',
		AMPERSAND = '&',
		EQUALS = '='
	};

	const Type type;
	const std::string value;
	// True only for text typed without quoting, escaping or expansion.
	const bool plain = true;
};

bool LexLine(std::vector<Token> &tokens, const std::string_view &line, const Env &env);
