#pragma once
#include <string>

// Hash a regular file with bounded memory. Optional hook services cooperative IO.
int HashFile(const std::string &path, std::string &hex, void (*tick)() = nullptr);
