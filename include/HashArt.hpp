#pragma once
#include <ostream>
#include <string_view>

// A compact, lossy visual aid. Always retain the full SHA-256 for verification.
bool DrawHashArt(std::string_view sha256, std::ostream &output);
