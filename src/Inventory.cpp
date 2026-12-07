// SPDX-License-Identifier: MIT
#include "Inventory.hpp"
#include "FileTree.hpp"
#include <cerrno>
#include <filesystem>
#include <limits>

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
	if (fs::symlink_status(root, ec).type() != fs::file_type::directory)
		return ec ? ec.value() : ENOTDIR;
	const size_t including_root = limit == std::numeric_limits<size_t>::max() ? limit : limit + 1;
	return WalkFileTree(
		root,
		[&](const FileEntry &entry)
		{
			if (!entry.depth)
				return 0;
			out << "{\"path\":";
			JsonString(out, entry.path);
			out << ",\"type\":\""
				<< (entry.kind == FileKind::Directory ? "directory"
					: entry.kind == FileKind::Regular ? "file"
													  : "other")
				<< '"';
			if (entry.kind == FileKind::Regular)
				out << ",\"size\":" << entry.size;
			out << "}\n";
			return out ? 0 : EIO;
		},
		{including_root, 17});
}
