// SPDX-License-Identifier: MIT
#include "Commands.hpp"
#include "Development.hpp"
#include "FileHash.hpp"
#include "HashArt.hpp"
#include <cstring>

namespace Commands
{
void sha256sum(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "sha256sum: fs not initialized\n";
		return;
	}
	if (ctx.args.size() < 2)
	{
		ctx.err << "usage: sha256sum <files...>\n";
		return;
	}
	for (size_t i = 1; i < ctx.args.size(); ++i)
	{
		std::string digest;
		const int error = HashFile(ctx.args[i], digest, DevelopmentTick);
		if (error)
		{
			ctx.err << "sha256sum: " << ctx.args[i] << ": " << std::strerror(error) << '\n';
			continue;
		}
		const bool escape = ctx.args[i].find_first_of("\\\n\r") != std::string::npos;
		if (escape)
			ctx.out << '\\';
		ctx.out << digest << "  ";
		for (char c : ctx.args[i])
			if (c == '\\')
				ctx.out << "\\\\";
			else if (c == '\n')
				ctx.out << "\\n";
			else if (c == '\r')
				ctx.out << "\\r";
			else
				ctx.out << c;
		ctx.out << '\n';
	}
}
} // namespace Commands

namespace Commands
{
void fingerprint(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "fingerprint: fs not initialized\n";
		return;
	}
	if (ctx.args.size() != 2)
	{
		ctx.err << "usage: fingerprint <file>\n";
		return;
	}
	std::string digest;
	const int error = HashFile(ctx.args[1], digest, DevelopmentTick);
	if (error)
	{
		ctx.err << "fingerprint: " << std::strerror(error) << '\n';
		return;
	}
	ctx.out << "SHA-256 file fingerprint\n" << digest << '\n';
	DrawHashArt(digest, ctx.out);
}
} // namespace Commands
