#include "Commands.hpp"
#include <cassert>
#include <netinet/in.h>
#include <sstream>
#include <sys/socket.h>
#include <unistd.h>

Shell::Shell(int index)
	: ostr(std::cout),
	  console(index)
{
}
Shell::~Shell() = default;
void CliPrompt::prepareForNextLine()
{
}

int main()
{
	const int listener = socket(AF_INET, SOCK_STREAM, 0);
	assert(listener >= 0);
	sockaddr_in address{};
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	assert(bind(listener, reinterpret_cast<sockaddr *>(&address), sizeof address) == 0);
	socklen_t size = sizeof address;
	assert(getsockname(listener, reinterpret_cast<sockaddr *>(&address), &size) == 0);
	assert(listen(listener, 1) == 0);
	const auto port = std::to_string(ntohs(address.sin_port));
	std::vector<std::string> args{"netcheck", "127.0.0.1", port};
	Env env;
	Shell shell(0);
	std::ostringstream out, err;
	std::istringstream in;
	Commands::Context context{out, err, in, args, env, shell};
	Commands::netcheck(context);
	assert(err.str().empty());
	assert(out.str().starts_with("address\tport\tstate\tms\terrno\n"));
	assert(out.str().find("127.0.0.1\t" + port + "\topen\t") != std::string::npos);
	const int client = accept(listener, nullptr, nullptr);
	assert(client >= 0);
	char byte;
	assert(recv(client, &byte, 1, 0) == 0);
	close(client);
	close(listener);
	out.str("");
	args = {"netcheck", "127.0.0.1", "1-1024"};
	Commands::netcheck(context);
	assert(out.str().empty() && !err.str().empty());
}
