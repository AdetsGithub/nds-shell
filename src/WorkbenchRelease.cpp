// SPDX-License-Identifier: MIT
#include "WorkbenchRelease.hpp"
#include "FileCopy.hpp"
#include "FileHash.hpp"
#include "LaunchPolicy.hpp"
#include "ddev_storage.h"
#include <cerrno>
#include <cstdio>
#include <filesystem>

namespace fs = std::filesystem;
static int VerifiedCopy(const std::string &source, const std::string &target, const std::string &digest)
{
	const int restored = ddev_restore(target.c_str());
	if (restored)
		return restored;
	const std::string staging = target + ".workbench.tmp";
	if (std::remove(staging.c_str()) && errno != ENOENT)
		return errno;
	int error = CopyFileExclusive(source, staging);
	if (error)
		return error;
	std::string copied;
	error = HashFile(staging, copied);
	if (error || copied != digest)
	{
		(void)std::remove(staging.c_str());
		return error ? error : EIO;
	}
	return ddev_replace(staging.c_str(), target.c_str());
}

int PublishWorkbench(const std::string &root, const std::string &source)
{
	if (root.empty() || root.find('\0') != std::string::npos || source.find('\0') != std::string::npos)
		return EINVAL;
	NdsImage image;
	int error = ReadNdsImage(source, image);
	if (error)
		return error;
	std::string digest;
	if ((error = HashFile(source, digest)))
		return error;
	const auto target = (fs::path(root) / "apps/Workbench/Workbench.nds").string();
	if ((error = ddev_restore(target.c_str())))
		return error;
	std::error_code ec;
	const bool exists = fs::exists(target, ec);
	if (ec)
		return ec.value();
	if (exists)
	{
		std::string previous;
		if ((error = HashFile(target, previous)))
			return error;
		if (previous == digest)
			return 0;
		const auto archive = fs::path(root) / "archive/Workbench";
		fs::create_directories(archive, ec);
		if (ec)
			return ec.value();
		const auto backup = (archive / (previous + ".nds")).string();
		if ((error = ddev_restore(backup.c_str())))
			return error;
		const bool saved = fs::exists(backup, ec);
		if (ec)
			return ec.value();
		if (saved)
		{
			std::string verified;
			if ((error = HashFile(backup, verified)))
				return error;
			if (verified != previous)
				return EIO; // Never replace an unverified archive entry.
		}
		else if ((error = VerifiedCopy(target, backup, previous)))
			return error;
	}
	fs::create_directories(fs::path(target).parent_path(), ec);
	if (ec)
		return ec.value();
	if ((error = VerifiedCopy(source, target, digest)))
		return error;
	std::string published;
	error = HashFile(target, published);
	return error ? error : published == digest ? 0 : EIO;
}
