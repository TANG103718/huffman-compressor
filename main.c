#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#include <io.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
#define ACCESS(p) _access(p, 0)
#else
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#define MKDIR(p) mkdir(p, 0755)
#define RMDIR(p) rmdir(p)
#endif

#include "compress.h"
#include "decompress.h"
#include "archive.h"

static void get_time(struct timespec *ts)
{
#ifdef _WIN32
	LARGE_INTEGER freq, counter;
	QueryPerformanceFrequency(&freq);
	QueryPerformanceCounter(&counter);
	ts->tv_sec = counter.QuadPart / freq.QuadPart;
	ts->tv_nsec = (long)((counter.QuadPart % freq.QuadPart) * 1000000000 / freq.QuadPart);
#else
	clock_gettime(CLOCK_MONOTONIC, ts);
#endif
}

static void fmt_size(uint64_t sz, char *buf, int bsz)
{
	if (sz < 1024ULL)
		snprintf(buf, bsz, "%llu B", sz);
	else if (sz < 1024ULL * 1024)
		snprintf(buf, bsz, "%.2f KB", sz / 1024.0);
	else if (sz < 1024ULL * 1024 * 1024)
		snprintf(buf, bsz, "%.2f MB", sz / (1024.0 * 1024));
	else
		snprintf(buf, bsz, "%.2f GB", sz / (1024.0 * 1024 * 1024));
}

static void print_help(void)
{
	puts(
		 "用法:\n"
		 "  huf compress   [-o output.huf] <file1> [file2 ...]\n"
		 "  huf decompress [-d outdir]     <archive.huf>\n"
		 "  huf list                       <archive.huf>\n"
		 "  huf help\n"
		 "\n"
		 "选项:\n"
		 "  -o <file>   指定输出压缩文件名（默认: output.huf）\n"
		 "  -d <dir>    指定解压输出目录（默认: 当前目录）\n"
		 "\n"
		 "示例:\n"
		 "  huf compress -o result.huf a.txt b.bin\n"
		 "  huf decompress -d ./out result.huf\n"
		 "  huf list result.huf\n"
		 );
}

static int cmd_list(const char *archive_path)
{
	FILE *fp = fopen(archive_path, "rb");
	if (!fp) {
		perror(archive_path);
		return 1;
	}
	
	ArchiveHeader ahdr;
	if (fread(&ahdr, sizeof(ahdr), 1, fp) != 1 ||
		memcmp(ahdr.magic, ARCHIVE_MAGIC, 4) != 0) {
		fprintf(stderr, "非法归档文件\n");
		fclose(fp);
		return 1;
	}
	
	printf("归档: %s\n", archive_path);
	printf("%-40s %12s %12s %8s\n", "文件名", "原始大小", "压缩大小", "压缩率");
	printf("%s\n", "------------------------------------------------------------");
	
	uint64_t total_orig = 0, total_comp = 0;
	for (uint32_t i = 0; i < ahdr.file_count; i++) {
		FileEntryHeader hdr;
		if (fread(&hdr, sizeof(hdr), 1, fp) != 1) break;
		
		char fname[512] = {0};
		fread(fname, 1, hdr.name_len, fp);
		fname[hdr.name_len] = '\0';
		
		char s1[32], s2[32];
		fmt_size(hdr.original_size, s1, sizeof(s1));
		fmt_size(hdr.compressed_size, s2, sizeof(s2));
		double ratio = hdr.original_size > 0
		? 100.0 * hdr.compressed_size / hdr.original_size : 0;
		
		printf("%-40s %12s %12s %7.1f%%\n", fname, s1, s2, ratio);
		total_orig += hdr.original_size;
		total_comp += hdr.compressed_size;
		fseek(fp, (long)hdr.compressed_size, SEEK_CUR);
	}
	
	printf("%s\n", "------------------------------------------------------------");
	char s1[32], s2[32];
	fmt_size(total_orig, s1, sizeof(s1));
	fmt_size(total_comp, s2, sizeof(s2));
	double ratio = total_orig > 0 ? 100.0 * total_comp / total_orig : 0;
	printf("%-40s %12s %12s %7.1f%%\n", "合计", s1, s2, ratio);
	
	fclose(fp);
	return 0;
}

int main(int argc, char *argv[])
{
	if (argc < 2) {
		print_help();
		return 0;
	}
	
	const char *cmd = argv[1];
	
	if (strcmp(cmd, "compress") == 0 || strcmp(cmd, "c") == 0) {
		const char *output = "output.huf";
		int i = 2;
		if (i < argc && strcmp(argv[i], "-o") == 0) {
			i++;
			if (i < argc) output = argv[i++];
		}
		if (i >= argc) {
			fprintf(stderr, "错误：未指定输入文件\n");
			return 1;
		}
		
		const char **files = (const char**)(argv + i);
		int file_count = argc - i;
		
		struct timespec t0, t1;
		get_time(&t0);
		
		int ret = compress_files(files, file_count, output);
		
		get_time(&t1);
		double elapsed = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) * 1e-9;
		
		if (ret == 0) {
			printf("压缩完成 → %s (耗时 %.3f 秒)\n", output, elapsed);
		}
		return ret == 0 ? 0 : 1;
	}
	
	if (strcmp(cmd, "decompress") == 0 || strcmp(cmd, "x") == 0) {
		const char *outdir = ".";
		int i = 2;
		if (i < argc && strcmp(argv[i], "-d") == 0) {
			i++;
			if (i < argc) outdir = argv[i++];
		}
		if (i >= argc) {
			fprintf(stderr, "错误：未指定归档文件\n");
			return 1;
		}
		
		FILE *fp = fopen(argv[i], "rb");
		if (!fp) {
			perror(argv[i]);
			return 1;
		}
		
		struct timespec t0, t1;
		get_time(&t0);
		
		int ret = decompress_stream(fp, outdir);
		
		get_time(&t1);
		double elapsed = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) * 1e-9;
		
		fclose(fp);
		
		if (ret == 0) {
			printf("解压完成 (耗时 %.3f 秒)\n", elapsed);
		}
		return ret == 0 ? 0 : 1;
	}
	
	if (strcmp(cmd, "list") == 0 || strcmp(cmd, "l") == 0) {
		if (argc < 3) {
			fprintf(stderr, "错误：未指定归档文件\n");
			return 1;
		}
		return cmd_list(argv[2]);
	}
	
	print_help();
	return 0;
}
