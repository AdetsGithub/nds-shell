// SPDX-License-Identifier: MIT
#include "ChecksumManifest.hpp"
#include <cerrno>

int ReadChecksumRecord(std::istream &input, ChecksumRecord &record, bool &done)
{
	record = {};
	done = false;
	std::string line;
	char c;
	bool newline = false;
	while (input.get(c))
	{
		if (c == '\n')
		{
			newline = true;
			break;
		}
		if (line.size() == 1024)
			return E2BIG;
		line += c;
	}
	if (input.bad() || (input.fail() && !input.eof()))
		return EIO;
	if (line.empty() && !newline && input.eof())
	{
		done = true;
		return 0;
	}
	if (newline && !line.empty() && line.back() == '\r')
		line.pop_back();
	const bool escaped = line.starts_with('\\');
	const size_t start = escaped ? 1 : 0;
	if (line.size() < start + 67 || line[start + 64] != ' ' || (line[start + 65] != ' ' && line[start + 65] != '*'))
		return EINVAL;
	for (size_t i = start; i < start + 64; ++i)
	{
		const char digit = line[i];
		if (digit >= '0' && digit <= '9')
			record.digest += digit;
		else if (digit >= 'a' && digit <= 'f')
			record.digest += digit;
		else if (digit >= 'A' && digit <= 'F')
			record.digest += digit + ('a' - 'A');
		else
			return EINVAL;
	}
	for (size_t i = start + 66; i < line.size(); ++i)
	{
		c = line[i];
		if (!c)
			return EINVAL;
		if (escaped && c == '\\')
		{
			if (++i == line.size())
				return EINVAL;
			c = line[i];
			if (c == 'n')
				c = '\n';
			else if (c == 'r')
				c = '\r';
			else if (c != '\\')
				return EINVAL;
		}
		record.filename += c;
	}
	return 0;
}
std::string ChecksumLabel(const std::string &filename)
{
	constexpr char digits[] = "0123456789abcdef";
	std::string label;
	for (unsigned char c : filename)
	{
		if (c == '\\')
			label += "\\\\";
		else if (c >= 32 && c <= 126)
			label += char(c);
		else
		{
			label += "\\x";
			label += digits[c >> 4];
			label += digits[c & 15];
		}
	}
	return label;
}
