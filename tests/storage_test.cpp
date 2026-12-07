#include "Storage.hpp"

#include <cassert>
#include <cstring>
#include <sys/stat.h>

static bool generic_mount, native_present, native_directory, cwd_ok;
static int mounts, cwd_changes;

extern "C" bool fatInitDefault()
{
	++mounts;
	return generic_mount;
}

extern "C" int __wrap_stat(const char *path, struct stat *st)
{
	assert(std::strcmp(path, "sd:/") == 0);
	st->st_mode = native_directory ? S_IFDIR : S_IFREG;
	return native_present ? 0 : -1;
}

extern "C" int __wrap_chdir(const char *path)
{
	assert(std::strcmp(path, "sd:/") == 0);
	++cwd_changes;
	return cwd_ok ? 0 : -1;
}

#ifdef NDSH_DSI_NATIVE_SD
extern "C" const void *__wrap_dldiGetInternal();
#endif

int main()
{
#ifdef NDSH_DSI_NATIVE_SD
	assert(std::strcmp(FilesystemRoot(), "sd:/") == 0);
	assert(__wrap_dldiGetInternal() == nullptr);
	// Loader selected fat:, generic init reported failure, but native sd: exists.
	generic_mount = false;
	native_present = native_directory = cwd_ok = true;
	assert(InitFilesystem());
	assert(cwd_changes == 1);
	// A generic success must never substitute for missing native storage.
	generic_mount = true;
	native_present = false;
	assert(!InitFilesystem());
	assert(cwd_changes == 1);
	native_present = true;
	native_directory = false;
	assert(!InitFilesystem());
	assert(cwd_changes == 1);
	native_directory = true;
	cwd_ok = false;
	assert(!InitFilesystem());
	assert(cwd_changes == 2);
	assert(mounts == 4);
#else
	assert(std::strcmp(FilesystemRoot(), "/") == 0);
	generic_mount = false;
	assert(!InitFilesystem());
	generic_mount = true;
	assert(InitFilesystem());
	assert(mounts == 2 && cwd_changes == 0);
#endif
}
