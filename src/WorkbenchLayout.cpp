// SPDX-License-Identifier: MIT
#include "WorkbenchLayout.hpp"
#include "FileHash.hpp"
#include <cerrno>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace fs = std::filesystem;

static bool Relative(const std::string &path)
{
	if (path.empty() || path.front() == '/' || path.find(':') != std::string::npos)
		return false;
	for (const auto &component : fs::path(path))
		if (component == "." || component == ".." || component.empty())
			return false;
	return true;
}

int MoveWithReceipt(
	const std::string &root, const std::string &source, const std::string &destination, const std::string &receipt)
{
	if (!Relative(source) || !Relative(destination) || !Relative(receipt))
		return EINVAL;
	const fs::path from = fs::path(root) / source, to = fs::path(root) / destination;
	const fs::path journal = fs::path(root) / receipt;
	std::error_code ec;
	const bool have_source = fs::exists(from, ec);
	if (ec)
		return ec.value();
	const bool have_destination = fs::exists(to, ec);
	if (ec)
		return ec.value();
	if (have_source && have_destination)
		return EEXIST;
	if (!have_source && !have_destination)
		return ENOENT;
	std::string digest;
	int error = HashFile((have_source ? from : to).string(), digest);
	if (error)
		return error;
	const std::string record = "DSi workbench move v1\n" + source + "\n" + destination + "\n" + digest + "\n";
	const bool have_journal = fs::exists(journal, ec);
	if (ec)
		return ec.value();
	if (have_journal)
	{
		std::ifstream input(journal, std::ios::binary);
		if (!input)
			return EIO;
		const std::string saved((std::istreambuf_iterator<char>(input)), {});
		if (saved != record)
			return EINVAL;
	}
	else
	{
		// An unrelated existing destination must never be adopted as our move.
		if (!have_source)
			return EEXIST;
		fs::create_directories(journal.parent_path(), ec);
		if (ec)
			return ec.value();
		const auto temporary = journal.string() + ".tmp";
		std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
		output << record;
		output.close();
		if (!output)
			return EIO;
		fs::rename(temporary, journal, ec);
		if (ec)
			return ec.value();
	}
	if (!have_source)
		return 0; // Already completed; hash and receipt checked above.
	fs::create_directories(to.parent_path(), ec);
	if (ec)
		return ec.value();
	fs::rename(from, to, ec);
	if (ec)
		return ec.value();
	std::string verified;
	error = HashFile(to.string(), verified);
	return error ? error : verified == digest ? 0 : EIO;
}

int OrganizeWorkbench(const std::string &root)
{
	// Keep BOOT.NDS, _nds, game/save pairs and the recovery launcher at their
	// established locations. This migration only moves five known artifacts.
	static constexpr const char *moves[][2] = {
		{"NDS/DSiSSH.nds", "apps/DSiSSH/DSiSSH.nds"},
		{"NDS/DSiWiFi.nds", "apps/DSiWiFi/DSiWiFi.nds"},
		{"NDS/nds-shell-dsi.nds", "apps/nds-shell/nds-shell.nds"},
		{"NDS/nds-shell-baseline.nds", "archive/nds-shell/nds-shell-baseline.nds"},
		{"ndsh-probe.txt", "archive/development/ndsh-probe.txt"},
	};
	for (size_t i = 0; i < sizeof moves / sizeof moves[0]; ++i)
	{
		const int error =
			MoveWithReceipt(root, moves[i][0], moves[i][1], "Workbench/migrations/001-" + std::to_string(i) + ".txt");
		if (error)
			return error;
	}
	for (const char *directory : {"notes", "reports", "manifests"})
	{
		std::error_code ec;
		fs::create_directories(fs::path(root) / "Workbench" / directory, ec);
		if (ec)
			return ec.value();
	}
	return 0;
}
