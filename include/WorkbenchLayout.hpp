#pragma once
#include <string>

// A reversible, idempotent metadata move. Receipt binds both paths and SHA-256.
int MoveWithReceipt(
	const std::string &root, const std::string &source, const std::string &destination, const std::string &receipt);
int OrganizeWorkbench(const std::string &root);
