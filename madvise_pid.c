// SPDX-License-Identifier: GPL-2.0
#define _GNU_SOURCE
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/syscall.h>

static void usage(void)
{
	printf("madvise_pid PID ADVICE START END\n\n");
	printf("Arguments:\n");
	printf("\t<PID>\n");
	printf("\t\tA process ID to give the advice to.\n\n");
	printf("\t<ADVICE>\n");
	printf("\t\tcold\t\t- Deactivate a given range of pages\n");
	printf("\t\tcollapse\t- Collapse pages in a given range into THPs\n");
	printf("\t\tpageout\t\t- Reclaim a given range of pages\n");
	printf("\t\twillneed\t- The specified data will be accessed in the near future\n");
	printf("\n\t\tSee madvise(2) for more details.\n\n");
	printf("\t<START>/<END>\n");
	printf("\t\tStart and end addressed for the advice. Must be page-aligned.\n\n");
}

static void error(const char *fmt, ...)
{
	if (fmt) {
		va_list argp;

		va_start(argp, fmt);
		vfprintf(stderr, fmt, argp);
		va_end(argp);
		printf("\n");
	}

	usage();
	exit(-1);
}

static int pidfd_open(pid_t pid, unsigned int flags)
{
	return syscall(SYS_pidfd_open, pid, flags);
}

int main(int argc, const char *argv[])
{
	unsigned long pid, start, end, page_size;
	struct iovec vec;
	ssize_t ret;
	int advice;
	char *err;
	int fd;

	if (argc != 5)
		error(NULL);

	pid = strtoul(argv[1], &err, 10);
	if (*err || err == argv[1] ||
	    pid > INT_MAX || (pid_t)pid <= 0) {
		error("Invalid PID\n");
	}

	fd = pidfd_open(pid, 0);
	if (fd < 0)
		perror("pidfd_open()"), exit(-1);

	if (!strcmp(argv[2], "cold"))
		advice = MADV_COLD;
	else if (!strcmp(argv[2], "collapse"))
		advice = MADV_COLLAPSE;
	else if (!strcmp(argv[2], "pageout"))
		advice = MADV_PAGEOUT;
	else if (!strcmp(argv[2], "willneed"))
		advice = MADV_WILLNEED;
	else
		error("Unknown advice: %s\n", argv[2]);

	page_size = sysconf(_SC_PAGE_SIZE);

	start = strtoul(argv[3], &err, 0);
	if (*err || err == argv[3])
		error("Cannot parse start address\n");
	if (start % page_size)
		error("Start address is not aligned to page size\n");
	end = strtoul(argv[4], &err, 0);
	if (*err || err == argv[4])
		error("Cannot parse end address\n");
	if (end % page_size)
		error("End address is not aligned to page size\n");

	vec.iov_base = (void *)start;
	vec.iov_len = end - start;

	ret = process_madvise(fd, &vec, 1, advice, 0);
	if (ret < 0)
		perror("process_madvise"), exit(-1);

	if ((unsigned long)ret != end - start)
		printf("Partial advice occurred. Stopped at %#lx\n", start + ret);

	return 0;
}
