// SPDX-License-Identifier: MIT
#include "Inventory.hpp"
#include <cerrno>
#include <filesystem>

namespace fs = std::filesystem;

static void JsonString(std::ostream &out, const std::string &value)
{
	constexpr char hex[] = "0123456789abcdef";
	out << '"';
	for (unsigned char c : value)
		if (c == '"' || c == '\\')
			out << '\\' << c;
		else if (c < 32 || c >= 127)
			out << "\\u00" << hex[c >> 4] << hex[c & 15];
		else
			out << c;
	out << '"';
}

int WriteInventory(const std::string &root, std::ostream &out, size_t limit)
{
	std::error_code ec;
	fs::recursive_directory_iterator it(root, fs::directory_options::none, ec), end;
	if (ec)
		return ec.value();
	size_t count = 0;
	while (it != end)
	{
		if (count++ == limit)
			return E2BIG;
		const auto &entry = *it;
		const auto type = entry.symlink_status(ec).type();
		if (ec)
			return ec.value();
		const bool directory = type == fs::file_type::directory;
		out << "{\"path\":";
		JsonString(out, entry.path().string());
		out << ",\"type\":\"" << (directory ? "directory" : type == fs::file_type::regular ? "file" : "other") << '"';
		if (type == fs::file_type::regular)
		{
			const auto size = entry.file_size(ec);
			if (ec)
				return ec.value();
			out << ",\"size\":" << size;
		}
		out << "}\n";
		if (!out)
			return EIO;
		// Bound stack and traversal depth as well as total entries.
		if (directory && it.depth() >= 16)
			return E2BIG;
		it.increment(ec);
		if (ec)
			return ec.value();
	}
	return out ? 0 : EIO;
}
