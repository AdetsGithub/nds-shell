// SPDX-License-Identifier: MIT
#include "ChecksumManifest.hpp"
#include "Commands.hpp"
#include "Development.hpp"
#include "FileHash.hpp"
#include "HashArt.hpp"
#include <cstring>
#include <fstream>

namespace Commands
{
static void Check(const Context &ctx)
{
	if (ctx.args.size() != 3)
	{
		ctx.err << "usage: sha256sum -c <manifest>\n";
		return;
	}
	std::ifstream input(ctx.args[2], std::ios::binary);
	if (!input)
	{
		ctx.err << "sha256sum: cannot open manifest\n";
		return;
	}
	unsigned verified = 0, mismatched = 0, unreadable = 0;
	for (unsigned entries = 0;; ++entries)
	{
		ChecksumRecord record;
		bool done;
		int error = ReadChecksumRecord(input, record, done);
		if (error || (!done && entries == 8192))
		{
			ctx.err << "sha256sum: manifest line " << entries + 1 << ": " << std::strerror(error ? error : E2BIG)
					<< " (verification incomplete)\n";
			return;
		}
		if (done)
		{
			if (!entries)
				ctx.err << "sha256sum: manifest has no records\n";
			else
				ctx.out << verified << " verified, " << mismatched << " mismatched, " << unreadable << " unreadable\n";
			if (!ctx.out)
				ctx.err << "sha256sum: report write failed (verification incomplete)\n";
			return;
		}
		std::string digest;
		error = HashFile(record.filename, digest, DevelopmentTick);
		ctx.out << ChecksumLabel(record.filename) << ": ";
		if (error)
		{
			++unreadable;
			ctx.out << "FAILED (" << std::strerror(error) << ")\n";
		}
		else if (digest != record.digest)
		{
			++mismatched;
			ctx.out << "FAILED\n";
		}
		else
		{
			++verified;
			ctx.out << "OK\n";
		}
		if (!ctx.out)
		{
			ctx.err << "sha256sum: report write failed (verification incomplete)\n";
			return;
		}
	}
}
void sha256sum(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "sha256sum: fs not initialized\n";
		return;
	}
	if (ctx.args.size() > 1 && ctx.args[1] == "-c")
	{
		Check(ctx);
		return;
	}
	if (ctx.args.size() < 2)
	{
		ctx.err << "usage: sha256sum <files...> | sha256sum -c <manifest>\n";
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
