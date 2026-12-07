#include "ChecksumManifest.hpp"
#include <cassert>
#include <cerrno>
#include <sstream>
int main()
{
	const std::string digest(64, 'a');
	ChecksumRecord record;
	bool done;
	std::istringstream input(digest + "  file with spaces\n" + std::string(64, 'A') + " *binary\r\n");
	assert(ReadChecksumRecord(input, record, done) == 0 && !done);
	assert(record.digest == digest && record.filename == "file with spaces");
	assert(ReadChecksumRecord(input, record, done) == 0 && !done);
	assert(record.digest == digest && record.filename == "binary");
	assert(ReadChecksumRecord(input, record, done) == 0 && done);
	input.clear();
	input.str("\\" + digest + "  line\\nreturn\\rslash\\\\");
	assert(ReadChecksumRecord(input, record, done) == 0 && !done);
	assert(record.filename == "line\nreturn\rslash\\");
	assert(ReadChecksumRecord(input, record, done) == 0 && done);
	assert(ChecksumLabel(std::string("x\n\r\x1b\\\0", 6)) == "x\\x0a\\x0d\\x1b\\\\\\x00");
	for (const auto &bad :
		 {std::string("\n"),
		  digest + "  ",
		  digest + "? file",
		  "g" + digest + "  file",
		  digest + "  " + std::string("bad\0file", 8),
		  "\\" + digest + "  bad\\q",
		  "\\" + digest + "  bad\\",
		  std::string(1025, 'x')})
	{
		input.clear();
		input.str(bad);
		assert(ReadChecksumRecord(input, record, done) != 0 && !done);
	}
	input.clear();
	input.str(digest + "  file");
	input.setstate(std::ios::badbit);
	assert(ReadChecksumRecord(input, record, done) == EIO && !done);
}
