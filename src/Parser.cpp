#include "Parser.hpp"
#include <charconv>
#include <filesystem>
#include <iostream>

namespace
{
bool IsRedirect(Token::Type type)
{
	return type == Token::Type::INPUT_REDIRECT || type == Token::Type::OUTPUT_REDIRECT;
}
bool IsWord(Token::Type type)
{
	return type == Token::Type::STRING || type == Token::Type::EQUALS;
}
struct Word
{
	std::string value;
	TokenIterator end;
	size_t equals = std::string::npos;
	bool plain = true, plain_name = true;
};
Word ReadWord(TokenIterator begin, TokenIterator end)
{
	Word word{{}, begin};
	for (; word.end != end && IsWord(word.end->type); ++word.end)
	{
		const auto &token = *word.end;
		if (token.type == Token::Type::EQUALS)
		{
			if (word.equals == std::string::npos)
				word.equals = word.value.size();
			word.value += '=';
		}
		else
		{
			word.value += token.value;
			word.plain = word.plain && token.plain;
			if (word.equals == std::string::npos)
				word.plain_name = word.plain_name && token.plain;
		}
	}
	return word;
}
bool Identifier(std::string_view name)
{
	auto letter = [](char c)
	{
		return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
	};
	if (name.empty() || !letter(name.front()))
		return false;
	for (char c : name)
		if (!letter(c) && !(c >= '0' && c <= '9'))
			return false;
	return true;
}
bool Descriptor(const Word &word)
{
	if (!word.plain || word.value.empty())
		return false;
	for (char c : word.value)
		if (c < '0' || c > '9')
			return false;
	return true;
}
bool ParseRedirect(TokenIterator &op, TokenIterator end, int descriptor, std::vector<IoRedirect> &redirects)
{
	const bool input = op->type == Token::Type::INPUT_REDIRECT;
	auto filename = op + 1;
	while (filename != end && filename->type == Token::Type::WHITESPACE)
		++filename;
	if (filename == end || !IsWord(filename->type))
	{
		std::cerr << "shell: filename expected after redirection\n";
		return false;
	}
	const auto word = ReadWord(filename, end);
	if (word.value.empty())
	{
		std::cerr << "shell: empty redirection filename\n";
		return false;
	}
	const int fd = descriptor < 0 ? (input ? 0 : 1) : descriptor;
	if ((input && fd != 0) || (!input && fd != 1 && fd != 2))
	{
		std::cerr << "shell: unsupported redirection descriptor\n";
		return false;
	}
	if (input)
	{
		std::error_code ec;
		if (!std::filesystem::exists(word.value, ec))
		{
			std::cerr << "shell: input file is unavailable\n";
			return false;
		}
	}
	redirects.push_back({fd, input ? IoRedirect::Direction::IN : IoRedirect::Direction::OUT, word.value});
	op = word.end;
	return true;
}
} // namespace

bool ParseTokens(
	const std::vector<Token> &tokens,
	std::vector<IoRedirect> &redirects,
	std::vector<EnvAssign> &envAssigns,
	std::vector<std::string> &args)
{
	for (const auto &token : tokens)
		if (token.value.find('\0') != std::string::npos)
		{
			std::cerr << "shell: NUL is not allowed in command arguments\n";
			return false;
		}
	// No command graph is executed until chaining/pipeline semantics exist.
	for (const auto &token : tokens)
		if (token.type == Token::Type::PIPE || token.type == Token::Type::OR || token.type == Token::Type::AND ||
			token.type == Token::Type::SEMICOLON || token.type == Token::Type::AMPERSAND)
		{
			std::cerr << "shell: command chaining and pipelines are not supported yet\n";
			return false;
		}
	bool first = false;
	const auto end = tokens.end();
	for (auto it = tokens.begin(); it != end;)
	{
		if (it->type == Token::Type::WHITESPACE)
		{
			++it;
			continue;
		}
		if (IsRedirect(it->type))
		{
			if (!ParseRedirect(it, end, -1, redirects))
				return false;
			continue;
		}
		const auto word = ReadWord(it, end);
		if (word.end == it)
			return false;
		if (word.end != end && IsRedirect(word.end->type) && Descriptor(word))
		{
			int fd;
			const auto parsed = std::from_chars(word.value.data(), word.value.data() + word.value.size(), fd);
			if (parsed.ec != std::errc{})
			{
				std::cerr << "shell: invalid file descriptor\n";
				return false;
			}
			it = word.end;
			if (!ParseRedirect(it, end, fd, redirects))
				return false;
			continue;
		}
		if (!first && word.plain_name && word.equals != std::string::npos &&
			Identifier(std::string_view(word.value).substr(0, word.equals)))
			envAssigns.emplace_back(word.value.substr(0, word.equals), word.value.substr(word.equals + 1));
		else
		{
			args.push_back(word.value);
			first = true;
		}
		it = word.end;
	}
	return true;
}
