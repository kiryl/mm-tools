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
#include <sys/stat.h>

#define PMD_SIZE_FILE_PATH "/sys/kernel/mm/transparent_hugepage/hpage_pmd_size"

static void usage(void)
{
	printf("madvise_file FILE ADVICE [START END]\n\n");
	printf("Arguments:\n");
	printf("\t<FILE>\n");
	printf("\t\tA file to give the advice to.\n\n");
	printf("\t\tUse \"./\" prefix if the file name is all digits.\n\n");
	printf("\t<ADVICE>\n");
	printf("\t\tcold\t\t- Deactivate a given range of pages\n");
	printf("\t\tcollapse\t- Collapse pages in a given range into THPs\n");
	printf("\t\tpageout\t\t- Reclaim a given range of pages\n");
	printf("\t\twillneed\t- The specified data will be accessed in the near future\n");
	printf("\n\t\tSee madvise(2) for more details.\n\n");
	printf("\t<START>/<END>\n");
	printf("\t\tStart and end offsets for the advice. Must be page-aligned.\n\n");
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

static unsigned long read_pmd_pagesize(void)
{
	int fd;
	char buf[20];
	ssize_t num_read;

	fd = open(PMD_SIZE_FILE_PATH, O_RDONLY);
	if (fd == -1)
		return 0;

	num_read = read(fd, buf, 19);
	if (num_read < 1) {
		close(fd);
		return 0;
	}
	buf[num_read] = '\0';
	close(fd);

	return strtoul(buf, NULL, 10);
}

int main(int argc, const char *argv[])
{
	unsigned long page_size, hpage_pmd_size;
	unsigned long start, end, addr;
	int advice, fd, ret;
	char *p, *err;

	if (argc != 3 && argc != 5)
		error(NULL);

	fd = open(argv[1], O_RDWR);
	if (fd < 0)
		perror("open"), exit(-1);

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
	hpage_pmd_size = read_pmd_pagesize();
	if (!hpage_pmd_size) {
		printf("Reading PMD pagesize failed. THP disable? No sysfs? Assume 2M.");
		hpage_pmd_size = 2UL << 20;
	}


	if (argc > 3) {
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
	} else {
		struct stat st;

		ret = fstat(fd, &st);
		if (ret)
			perror("fstat"), exit(-1);

		start = 0;
		end = st.st_size + page_size - 1;
		end &= ~(page_size - 1);
	}

	/*
	 * Allocate virtual address space to align the target mmap to PMD size
	 * Some advices require this.
	 */
	p = mmap(NULL, end - start + hpage_pmd_size, PROT_NONE,
		 MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
	if (p == MAP_FAILED)
		perror("mmap0"), exit(-1);
	addr = (unsigned long)p;
	addr += hpage_pmd_size - 1;
	addr &= ~(hpage_pmd_size - 1);

	p = mmap((void *)addr, end - start,
		 PROT_READ | PROT_WRITE,
		 MAP_SHARED | MAP_FIXED | MAP_POPULATE, fd, start);
	if (p == MAP_FAILED)
		perror("mmap"), exit(-1);

	ret = madvise(p, end - start, advice);
	if (ret)
		perror("madvise"), exit(-1);

	return 0;
}
