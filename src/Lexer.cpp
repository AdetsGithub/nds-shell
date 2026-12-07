#include "Lexer.hpp"

#include <cctype>
#include <iostream>

using StrItr = std::string_view::const_iterator;

static bool EscapeInUnquotedString(StrItr &itr, const StrItr &lineEnd, std::string &currentToken)
{
	// `itr` is pointing at the initial `\`.
	// Only escape spaces, backslashes, and equals.
	// Otherwise, omit the backslash.
	if (itr + 1 == lineEnd)
	{
		std::cerr << "\e[91mshell: incomplete escape\e[39m\n";
		return false;
	}
	switch (*(++itr))
	{
	case ' ':
		currentToken += ' ';
		break;
	case '=':
		currentToken += '=';
		break;
	case '\\':
		currentToken += '\\';
		break;
	default:
		currentToken += *itr;
	}
	return true;
}

static bool EscapeInDollarSignSinqleQuoteString(StrItr &itr, const StrItr &lineEnd, std::string &currentToken)
{
	// `itr` is pointing at the initial `\`.
	if (itr + 1 == lineEnd)
	{
		std::cerr << "\e[91mshell: incomplete escape\e[39m\n";
		return false;
	}
	switch (*(++itr))
	{
	case '"':
		currentToken += '"';
		break;
	case '\\':
		currentToken += '\\';
		break;
	case '$':
		// yes, for some odd reason, (ba)sh doesn't consume the `\` in this case.
		currentToken += "\\$";
		break;
	case 'n':
		currentToken += '\n';
		break;
	case 'e':
		currentToken += '\e';
		break;
	case 't':
		currentToken += '\t';
		break;
	case 'b':
		currentToken += '\b';
		break;
	case 'r':
		currentToken += '\r';
		break;
	}
	return true;
}

static bool EscapeInDoubleQuoteString(StrItr &itr, const StrItr &lineEnd, std::string &currentToken)
{
	// `itr` is pointing at the initial `\`.
	if (itr + 1 == lineEnd)
	{
		std::cerr << "\e[91mshell: incomplete escape\e[39m\n";
		return false;
	}
	switch (*(++itr))
	{
	case '"':
		currentToken += '"';
		break;
	case '\\':
		currentToken += '\\';
		break;
	case '$':
		currentToken += '$';
		break;
	default:
		currentToken += *itr;
	}
	return true;
}

static void InsertVariable(StrItr &itr, const StrItr &lineEnd, std::string &currentToken, const Env &env)
{
	auto end = itr + 1;
	while (end < lineEnd && (std::isalnum(static_cast<unsigned char>(*end)) || *end == '_'))
		++end;
	if (end == itr + 1)
	{
		currentToken += '$';
		return;
	}
	const std::string name(itr + 1, end);
	if (const auto found = env.find(name); found != env.end())
		currentToken += found->second;
	itr = end - 1;
}

static bool LexDoubleQuoteString(StrItr &itr, const StrItr &lineEnd, std::string &currentToken, const Env &env)
{
	// itr is pointing at the opening `"`.
	for (++itr; itr < lineEnd && *itr != '"'; ++itr)
		switch (*itr)
		{
		case '\\':
			if (!EscapeInDoubleQuoteString(itr, lineEnd, currentToken))
				return false;
			break;

		case '$':
			InsertVariable(itr, lineEnd, currentToken, env);
			break;

		default:
			currentToken += *itr;
		}

	if (itr == lineEnd)
	{
		std::cerr << "\e[91mshell: closing `\"` not found\e[39m\n";
		return false;
	}

	return true;
}

// NOTHING can be escaped in '' strings.
// don't believe me? run `echo '\'hi\''` and it will print `\hi'` go into "finish the string" mode.
static bool LexSingleQuoteString(StrItr &itr, const StrItr &lineEnd, std::string &currentToken)
{
	// `itr` is pointing at the opening `'`.
	for (++itr; itr < lineEnd && *itr != '\''; ++itr)
		currentToken += *itr;

	if (itr == lineEnd)
	{
		std::cerr << "\e[91mshell: closing `'` not found\e[39m\n";
		return false;
	}

	return true;
}

// this is for the $'' form of string literal. unlike "" and '', it will escape characters
// like newline (\n), escape (\e), tab (\t), backspace (\b), carriage return (\r) etc.
// like '', it does not perform variable substitution.
static bool LexDollarSignSingleQuoteString(StrItr &itr, const StrItr &lineEnd, std::string &currentToken)
{
	// `itr` is pointing at the opening `'`.
	for (++itr; itr < lineEnd && *itr != '\''; ++itr)
		switch (*itr)
		{
		case '\\':
			if (!EscapeInDollarSignSinqleQuoteString(itr, lineEnd, currentToken))
				return false;
			break;

		default:
			currentToken += *itr;
		}

	if (itr == lineEnd)
	{
		std::cerr << "\e[91mshell: closing `'` not found\e[39m\n";
		return false;
	}

	return true;
}

bool LexLine(std::vector<Token> &tokens, const std::string_view &line, const Env &env)
{
	tokens.clear();

	const auto lineEnd = line.cend();
	std::string currentToken;
	bool explicit_word = false, plain = true;

	const auto pushAndClear = [&]
	{
		tokens.emplace_back(Token::Type::STRING, currentToken, plain);
		currentToken.clear();
		explicit_word = false;
		plain = true;
	};

	const auto pushAndClearIfNotEmpty = [&]
	{
		if (explicit_word || !currentToken.empty())
			pushAndClear();
		else
			plain = true;
	};

	for (auto itr = line.cbegin(); itr < lineEnd; ++itr)
	{
		if (std::isspace(static_cast<unsigned char>(*itr)))
		{
			pushAndClearIfNotEmpty();
			if (tokens.empty() || tokens.back().type != Token::Type::WHITESPACE)
				tokens.emplace_back(Token::Type::WHITESPACE);
			continue;
		}

		switch (*itr)
		{
		case '\\':
			explicit_word = true;
			plain = false;
			if (!EscapeInUnquotedString(itr, lineEnd, currentToken))
				return false;
			break;

		case '\'':
			explicit_word = true;
			plain = false;
			if (!LexSingleQuoteString(itr, lineEnd, currentToken))
				return false;
			break;

		case '"':
			explicit_word = true;
			plain = false;
			if (!LexDoubleQuoteString(itr, lineEnd, currentToken, env))
				return false;
			break;

		case '=':
			pushAndClearIfNotEmpty();
			tokens.emplace_back(Token::Type::EQUALS);
			break;

		case '$':
		{
			plain = false;
			const auto next = itr + 1 == lineEnd ? '\0' : *(itr + 1);
			if (next == '\'')
			{
				explicit_word = true;
				if (!LexDollarSignSingleQuoteString(++itr, lineEnd, currentToken))
					return false;
			}
			else if (next == '"')
			// noticed this when playing around with ba(sh):
			// $"" strings are treated the same as "", so just consume the `$`.
			{
				explicit_word = true;
				if (!LexDoubleQuoteString(++itr, lineEnd, currentToken, env))
					return false;
			}
			else
				InsertVariable(itr, lineEnd, currentToken, env);
			break;
		}

		case ';':
			pushAndClearIfNotEmpty();
			tokens.emplace_back(Token::Type::SEMICOLON);
			break;

		case '<':
			pushAndClearIfNotEmpty();
			tokens.emplace_back(Token::Type::INPUT_REDIRECT);
			break;

		case '>':
			pushAndClearIfNotEmpty();
			tokens.emplace_back(Token::Type::OUTPUT_REDIRECT);
			break;

		case '|':
			pushAndClearIfNotEmpty();
			if (itr + 1 < lineEnd && *(itr + 1) == '|')
			{
				++itr;
				tokens.emplace_back(Token::Type::OR);
			}
			else
				tokens.emplace_back(Token::Type::PIPE);
			break;

		case '&':
			pushAndClearIfNotEmpty();
			if (itr + 1 < lineEnd && *(itr + 1) == '&')
			{
				++itr;
				tokens.emplace_back(Token::Type::AND);
			}
			else
				tokens.emplace_back(Token::Type::AMPERSAND);
			break;

		default:
			currentToken += *itr;
		}
	}

	pushAndClearIfNotEmpty();

	return true;
}
