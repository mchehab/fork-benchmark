// SPDX-License-Identifier: MIT
#define _DEFAULT_SOURCE

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
	if (argc != 3 || strcmp(argv[1], "-1")) {
		fprintf(stderr, "Usage: %s -1 DIRECTORY\n", argv[0]);
		return 2;
	}

	DIR *directory = opendir(argv[2]);
	if (!directory) {
		perror(argv[2]);
		return 1;
	}

	struct dirent *entry;
	int result = 0;
	for (;;) {
		errno = 0;
		entry = readdir(directory);
		if (!entry) {
			result = errno;
			break;
		}
		if (entry->d_name[0] == '.')
			continue;
		if (puts(entry->d_name) == EOF) {
			perror("write directory entry");
			closedir(directory);
			return 1;
		}
	}

	if (closedir(directory) && !result)
		result = errno;
	if (result) {
		errno = result;
		perror("read directory");
		return 1;
	}
	return 0;
}
