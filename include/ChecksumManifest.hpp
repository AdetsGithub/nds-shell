// SPDX-License-Identifier: MIT
#pragma once
#include <istream>
#include <string>
struct ChecksumRecord
{
	std::string digest, filename;
};
// Read one GNU SHA-256 record, including escaped filenames. Bound line memory.
// EOF with no remaining record sets done; malformed/oversized lines return errno.
int ReadChecksumRecord(std::istream &input, ChecksumRecord &record, bool &done);
std::string ChecksumLabel(const std::string &filename);
