// SPDX-License-Identifier: MIT
#pragma once
#include <string>

// Publish a verified local ROM at apps/Workbench/Workbench.nds. Preserve the
// previous bytes in archive/Workbench before recoverable FAT replacement.
int PublishWorkbench(const std::string &root, const std::string &source);
