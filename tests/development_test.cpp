#include "CliPrompt.hpp"
#include "Development.hpp"
#include <cassert>
#include <cstring>
static DdevHooks registered;
extern "C"
{
	int ddev_nds_init(const char *, const char *, const DdevHooks *hooks)
	{
		registered = *hooks;
		return 0;
	}
	void ddev_nds_tick(void)
	{
	}
	void ddev_nds_stop(void)
	{
	}
	int ddev_nds_enabled(void)
	{
		return 1;
	}
	int ddev_nds_testing(void)
	{
		return 0;
	}
	const char *ddev_nds_startup_stage(void)
	{
		return "ready";
	}
	const char *ddev_nds_running_path(void)
	{
		return "";
	}
	void ddev_nds_input(unsigned *, unsigned *, unsigned *, unsigned *)
	{
	}
	int ddev_nds_launch(const char *)
	{
		return 0;
	}
	int ddev_nds_capture(const char *)
	{
		return 0;
	}
}
void CliPrompt::prepareForNextLine()
{
}
int main()
{
	DevelopmentInit();
	char result[256]{};
	assert(registered.test);
	assert(registered.test("publish", result, sizeof result) == ENOTSUP);
	assert(registered.test("smoke", result, sizeof result) == 0);
	assert(std::strcmp(result, "{\"test\":\"smoke\",\"parser\":true,\"build\":\"test123\"}") == 0);
	assert(registered.test("syntax", result, sizeof result) == 0);
	assert(std::strstr(result, "\"bounded_input\":true"));
	assert(registered.idle());
	{
		DevelopmentCommandGuard guard;
		assert(!registered.idle());
	}
	assert(registered.idle());
}

const char *FilesystemRoot()
{
	return "sd:/";
}
