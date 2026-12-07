#include "Storage.hpp"

#include <fat.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef NDSH_DSI_NATIVE_SD
	#include <nds/disc_io.h>

// A legacy loader can patch DLDI with a driver that stalls even after sd: has
// mounted. This DSi-only build never probes flashcart storage.
extern "C" const DISC_INTERFACE *__wrap_dldiGetInternal()
{
	return nullptr;
}
#endif

const char *FilesystemRoot()
{
#ifdef NDSH_DSI_NATIVE_SD
	return "sd:/";
#else
	return "/";
#endif
}

bool InitFilesystem()
{
	const bool mounted = fatInitDefault();
#ifdef NDSH_DSI_NATIVE_SD
	// A loader's argv can select a missing fat: device even when sd: mounted.
	// Judge the native device itself and explicitly select it as the cwd.
	(void)mounted;
	struct stat st
	{
	};
	return stat("sd:/", &st) == 0 && S_ISDIR(st.st_mode) && chdir("sd:/") == 0;
#else
	return mounted;
#endif
}
