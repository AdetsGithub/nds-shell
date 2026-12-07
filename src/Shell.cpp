#include "Shell.hpp"
#include "CliPrompt.hpp"
#include "Commands.hpp"
#include "Consoles.hpp"
#include "Development.hpp"
#include "Lexer.hpp"
#include "Parser.hpp"
#include "Storage.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;

class Shell::ScopedStreams
{
	Shell &shell;
	std::istream *previous_input;
	std::ostream *previous_output, *previous_error;
	std::vector<std::unique_ptr<std::istream>> inputs;
	std::vector<std::unique_ptr<std::ostream>> outputs;

public:
	explicit ScopedStreams(Shell &owner)
		: shell(owner),
		  previous_input(owner.in),
		  previous_output(owner.out),
		  previous_error(owner.err)
	{
	}
	~ScopedStreams()
	{
		shell.in = previous_input;
		shell.out = previous_output;
		shell.err = previous_error;
	}
	bool Redirect(const IoRedirect &redirect)
	{
		if (redirect.direction == IoRedirect::Direction::IN)
		{
			auto stream = shell.RedirectInputFromFile(redirect.fd, redirect.filename);
			if (!stream)
				return false;
			inputs.push_back(std::move(stream));
		}
		else
		{
			auto stream = shell.RedirectOutputToFile(redirect.fd, redirect.filename);
			if (!stream)
				return false;
			outputs.push_back(std::move(stream));
		}
		return true;
	}
};

std::ostream &operator<<(std::ostream &ostr, const Token &t)
{
	return ostr << (char)t.type << '(' << t.value << ')';
}

Shell::Shell(const int console)
	: ostr{
#ifdef NDSH_MULTICONSOLE
		Consoles::GetStream(console)
#else
		std::cout
#endif
	},
	  console{console}
{
	prompt.setOutputStream(ostr);
	if (!fsInitialized())
		return;
	std::error_code ec;
	env.emplace("PWD", fs::current_path(ec).string());
	const std::string root{FilesystemRoot()};
#ifdef NDSH_DEV_AGENT
	env.emplace("DONT_SAVE_HISTORY", "1");
#else
	prompt.setLineHistoryFromFile(root + ".ndsh_history");
	if (fs::exists(root + ".ndshrc", ec))
		SourceFile(root + ".ndshrc");
#endif
}

Shell::~Shell()
{
	// allow disabling history saving, melonDS freezes upon writing any file to disk
	if (!fsInitialized() || env.contains("DONT_SAVE_HISTORY"))
		return;

	// save everything afterwards; opening files in append mode corrupts them.
	// may just be a limitation of dkp's libfat
	std::ofstream historyFile{std::string{FilesystemRoot()} + ".ndsh_history"};
	for (const auto &line : prompt.getLineHistory())
		historyFile << line << '\n';
}

void Shell::SourceFile(const std::string &filepath)
{
	if (!fsInitialized())
	{
		ostr << "\e[91mshell: fs not initialized\e[39m\n";
		return;
	}

	std::error_code ec;
	if (!fs::exists(filepath, ec))
	{
		ostr << "\r[41mshell: file does not exist: " << filepath << "\e[39m\n";
		return;
	}

	std::ifstream file{filepath};
	if (!file)
	{
		ostr << "\e[91mshell: cannot open file: " << filepath << "\e[39m\n";
		return;
	}

	std::string line;
	while (std::getline(file, line) && !line.starts_with("return"))
		ProcessLine(line);
}

void Shell::ProcessLine(std::string_view line)
{
#ifdef NDSH_DEV_AGENT
	DevelopmentCommandGuard guard;
#endif
	if (line.empty())
		return;

	// Trim leading and trailing whitespace
	const auto first_non_whitespace = line.find_first_not_of(" \t\n\r");
	if (first_non_whitespace == std::string_view::npos)
		return;
	line = line.substr(first_non_whitespace, line.find_last_not_of(" \t\n\r") - first_non_whitespace + 1);

	if (line.empty())
		return;

	std::vector<Token> tokens;

	if (!LexLine(tokens, line, env) || tokens.empty())
		return;

	if (env.contains("DEBUG"))
	{ // debug tokens
		ostr << "\e[90mtokens: ";
		auto itr = tokens.cbegin();
		for (; itr < tokens.cend() - 1; ++itr)
			ostr << *itr << ' ';
		ostr << *itr << "\n\e[39m";
	}

	std::vector<std::string> args;
	std::vector<IoRedirect> redirects;
	std::vector<EnvAssign> envAssigns;

	if (!ParseTokens(tokens, redirects, envAssigns, args))
		return;

	if (args.empty() && envAssigns.empty())
	{
		ostr << "\e[91mshell: no args or env assigns\e[39m\n";
		return;
	}

	// Handle environment assignments.

	if (args.empty())
	{ // Standalone assignments - apply to shell env and return
		env.insert(envAssigns.cbegin(), envAssigns.cend());
		return;
	}

	if (env.contains("DEBUG"))
	{ // debug args
		ostr << "\e[90margs: ";
		auto itr = args.cbegin();
		for (; itr < args.cend() - 1; ++itr)
			ostr << '\'' << *itr << "' ";
		ostr << '\'' << *itr << "'\n\e[39m";
	}

	// Command with env assignments. Copy shell env then assign to it.
	Env commandEnv{env};
	commandEnv.insert(envAssigns.cbegin(), envAssigns.cend());

	// Fail before command execution if any requested stream could not be opened.
	ScopedStreams streams(*this);
	for (const auto &redirect : redirects)
		if (!streams.Redirect(redirect))
			return;

	const auto &command = args[0];

	std::error_code lookup_error;
	const std::string withExtension = command + ".ndsh";
	const bool script_exists = fsInitialized() && fs::exists(withExtension, lookup_error);
	if (lookup_error)
	{
		*err << "shell: command lookup: " << lookup_error.message() << '\n';
		return;
	}
	if (script_exists)
	{ // Treat .ndsh files as commands!
		SourceFile(withExtension);
		return;
	}

	if (const auto itr = Commands::MAP.find(command); itr != Commands::MAP.cend())
		itr->second({*out, *err, *in, args, commandEnv, *this});
	else
		*err << "\e[91mshell: unknown command\e[39m\n";
}

std::unique_ptr<std::ostream> Shell::RedirectOutputToFile(int fd, const std::string &filename)
{
	if (!fsInitialized())
	{
		*err << "\e[91mshell: fs not initialized\e[39m\n";
		return {};
	}

	auto fstrp = std::make_unique<std::ofstream>(filename);

	auto &fstr = *fstrp;
	if (!fstr)
	{
		*err << "\e[91mshell: cannot open file for writing: " << filename << "\e[39m\n";
		return {};
	}

	RedirectOutput(fd, fstr);
	return fstrp;
}

std::unique_ptr<std::istream> Shell::RedirectInputFromFile(int fd, const std::string &filename)
{
	if (!fsInitialized())
	{
		*err << "\e[91mshell: fs not initialized\e[39m\n";
		return {};
	}

	auto fstrp = std::make_unique<std::ifstream>(filename);

	auto &fstr = *fstrp;
	if (!fstr)
	{
		*err << "\e[91mshell: cannot open file for reading: " << filename << "\e[39m\n";
		return {};
	}

	RedirectInput(fd, fstr);
	return fstrp;
}

void Shell::RedirectInput(int fd, std::istream &istr)
{
	if (fd == 0)
		in = &istr;
	// in the future, a full file descriptor table???????
}

void Shell::RedirectOutput(int fd, std::ostream &ostr)
{
	if (fd == 1)
		out = &ostr;
	else if (fd == 2)
		err = &ostr;
	// in the future, a full file descriptor table???????
}

void Shell::StartPrompt()
{
#ifdef NDSH_DEV_AGENT
	DevelopmentPrompt(&prompt);
#endif
	ostr << "run 'help' for help\n\n";

	prompt.prepareForNextLine();
	prompt.printFullPrompt(false);

	while (pmMainLoop() && !shouldExit)
	{
#ifdef NDSH_THREADING
		threadYield();
	#ifdef NDSH_MULTICONSOLE
		if (!Consoles::IsFocused(console))
			continue;
	#endif
#else
		swiWaitForVBlank();
#endif

		prompt.update();

		if (prompt.enterPressed())
		{
#ifdef NDSH_DEV_AGENT
			if (!ddev_nds_testing())
#endif
				ProcessLine(prompt.getInput());
			prompt.prepareForNextLine();
			prompt.printFullPrompt(false);
		}

		if (prompt.foldPressed())
			// fold key exits, just like the other commands
			break;
	}
#ifdef NDSH_DEV_AGENT
	DevelopmentPrompt(nullptr);
#endif
}
