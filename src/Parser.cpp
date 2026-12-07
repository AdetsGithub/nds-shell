#include "Parser.hpp"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <iostream>

namespace
{

bool IsRedirect(Token::Type type)
{
	return type == Token::Type::INPUT_REDIRECT || type == Token::Type::OUTPUT_REDIRECT;
}

bool IsDescriptor(const Token &token)
{
	return token.type == Token::Type::STRING && !token.value.empty() &&
		   std::ranges::all_of(token.value, [](unsigned char c) { return c >= '0' && c <= '9'; });
}

TokenIterator RedirectFilename(TokenIterator op, TokenIterator end)
{
	auto filename = op + 1;
	while (filename != end && filename->type == Token::Type::WHITESPACE)
		++filename;
	return filename;
}

bool ParseRedirect(TokenIterator &itr, IoRedirect &ior, TokenIterator begin, TokenIterator end)
{
	const bool input = itr->type == Token::Type::INPUT_REDIRECT;
	const char op = input ? '<' : '>';
	const auto filename = RedirectFilename(itr, end);
	if (filename == end || filename->type != Token::Type::STRING)
	{
		std::cerr << "\e[91mshell: filename expected after `" << op << "`\e[39m\n";
		return false;
	}

	int fd = input ? 0 : 1;
	// Only an immediately adjacent numeric token is a descriptor. A command
	// word next to the operator (echo>file) remains a command argument.
	if (itr != begin && IsDescriptor(*(itr - 1)))
	{
		const auto &value = (itr - 1)->value;
		const auto result = std::from_chars(value.data(), value.data() + value.size(), fd);
		if (result.ec != std::errc{})
		{
			std::cerr << "\e[91mshell: invalid file descriptor\e[39m\n";
			return false;
		}
	}

	if ((input && fd != 0) || (!input && fd != 1 && fd != 2))
	{
		std::cerr << "\e[91mshell: unsupported redirection descriptor\e[39m\n";
		return false;
	}

	if (input)
	{
		std::error_code ec;
		if (!std::filesystem::exists(filename->value, ec))
		{
			std::cerr << "\e[91mshell: file `" << filename->value << "` does not exist\e[39m\n";
			return false;
		}
	}

	ior = {fd, input ? IoRedirect::Direction::IN : IoRedirect::Direction::OUT, filename->value};
	itr = filename;
	return true;
}

} // namespace

bool ParseTokens(
	const std::vector<Token> &tokens,
	std::vector<IoRedirect> &redirects,
	std::vector<EnvAssign> &envAssigns,
	std::vector<std::string> &args)
{
	const auto tokensBegin{tokens.cbegin()}, tokensEnd{tokens.cend()};
	bool firstArgPlaced{};

	// Control operators need an execution graph. Never silently merge commands.
	for (const auto &token : tokens)
		if (token.type == Token::Type::PIPE || token.type == Token::Type::OR || token.type == Token::Type::AND ||
			token.type == Token::Type::SEMICOLON || token.type == Token::Type::AMPERSAND)
		{
			std::cerr << "\e[91mshell: command chaining and pipelines are not supported yet\e[39m\n";
			return false;
		}

	// First pass: collect all redirections
	for (auto itr = tokensBegin; itr < tokensEnd; ++itr)
	{
		if (itr->type == Token::Type::INPUT_REDIRECT)
		{
			IoRedirect ior;
			if (!ParseRedirect(itr, ior, tokensBegin, tokensEnd))
				return false;
			redirects.push_back(ior);
		}
		else if (itr->type == Token::Type::OUTPUT_REDIRECT)
		{
			IoRedirect ior;
			if (!ParseRedirect(itr, ior, tokensBegin, tokensEnd))
				return false;
			redirects.push_back(ior);
		}
	}

	// Second pass: collect env assignments and command arguments
	for (auto itr = tokensBegin; itr < tokensEnd; ++itr)
	{
		switch (itr->type)
		{
		case Token::Type::STRING:
			// Descriptor tokens belong to the adjacent redirect, not argv.
			if (IsDescriptor(*itr) && itr + 1 != tokensEnd && IsRedirect((itr + 1)->type))
				break;
			// Check if this is an env assignment (KEY=VALUE before first
			// argument)
			// clang-format off
			if (!firstArgPlaced &&
				(itr + 1) < tokensEnd &&
				(itr + 1)->type == Token::Type::EQUALS &&
				(itr + 2) < tokensEnd &&
				(itr + 2)->type == Token::Type::STRING)
			// clang-format on
			{
				envAssigns.emplace_back(itr->value, (itr + 2)->value);
				itr += 2; // Skip past the = and value
			}
			else
			{
				args.emplace_back(itr->value);
				firstArgPlaced = true;
			}
			break;

		case Token::Type::INPUT_REDIRECT:
		case Token::Type::OUTPUT_REDIRECT:
			// Skip optional whitespace and the filename, as in the first pass.
			itr = RedirectFilename(itr, tokensEnd);
			break;

		case Token::Type::WHITESPACE:
		case Token::Type::PIPE:
		case Token::Type::OR:
		case Token::Type::AND:
		case Token::Type::SEMICOLON:
		case Token::Type::AMPERSAND:
		case Token::Type::EQUALS:
			// Ignore these for now
			break;
		}
	}

	return true;
}
