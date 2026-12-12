#ifndef TEST_FUZZ_FILE_INPUT_H
#define TEST_FUZZ_FILE_INPUT_H

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <unistd.h>

// The parsers of files read from a path, so a target writes its input to a file of its own first. The file is in the
// working directory and is removed on the way out; the name holds the process id so that two runs do not meet.
class CFuzzFile
{
	std::string m_Path;

public:
	CFuzzFile(const char *pPrefix, const char *pSuffix, const uint8_t *pData, size_t Size)
	{
		m_Path = std::string(pPrefix) + std::to_string(getpid()) + pSuffix;
		FILE *pFile = fopen(m_Path.c_str(), "wb");
		if(pFile != nullptr)
		{
			if(Size > 0)
				fwrite(pData, 1, Size, pFile);
			fclose(pFile);
		}
	}
	~CFuzzFile() { remove(m_Path.c_str()); }
	CFuzzFile(const CFuzzFile &) = delete;
	CFuzzFile &operator=(const CFuzzFile &) = delete;
	const char *Path() const { return m_Path.c_str(); }
};

#endif
