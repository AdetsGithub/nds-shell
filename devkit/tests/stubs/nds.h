#ifndef DDEV_NDS_STUB
#define DDEV_NDS_STUB
#include <stdint.h>
#define ARGV_MAGIC 0x5f617267
struct StubArgv { unsigned argvMagic; int argc; char **argv; };
extern struct StubArgv stub_argv;
#define __system_argv (&stub_argv)
#define BUS_CLOCK 33513982
#endif
