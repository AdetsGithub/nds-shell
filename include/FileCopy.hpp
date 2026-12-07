#pragma once
#include <string>
// Bounded stdio copy for SDKs lacking std::filesystem::copy_file. Never overwrite
// an existing destination; remove our partial destination on failure.
int CopyFileExclusive(const std::string &source, const std::string &destination, void (*tick)() = nullptr);
