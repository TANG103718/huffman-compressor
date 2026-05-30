#include "compress.h"
#include "huffman.h"
#include "bitio.h"
#include "archive.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define READ_BUF_SIZE (1 << 20)

static int count_freq(FILE *fp, uint64_t freq[ALPHABET_SIZE],
					  uint64_t *file_size)
{
	uint8_t *buf = malloc(READ_BUF_SIZE);
	if (!buf) return -1;
	memset(freq, 0, sizeof(uint64_t) * ALPHABET_SIZE);
	*file_size = 0;
	size_t n;
	rewind(fp);
	while ((n = fread(buf, 1, READ_BUF_SIZE, fp)) > 0) {
		for (size_t i = 0; i < n; i++)
			freq[buf[i]]++;
		*file_size += n;
	}
	free(buf);
	return ferror(fp) ? -1 : 0;
}

static int compress_file_to_stream(FILE *in, const char *filename, FILE *out)
{
	uint64_t freq[ALPHABET_SIZE];
	uint64_t file_size;
	if (count_freq(in, freq, &file_size) != 0) return -1;
	
	HuffNode *root = huff_build_tree(freq);
	if (!root) return -1;
	HuffCode codes[ALPHABET_SIZE];
	CanonicalTable ct;
	huff_build_codes(root, codes);
	huff_to_canonical(codes, &ct);
	huff_free_tree(root);
	
	FileEntryHeader hdr;
	memset(&hdr, 0, sizeof(hdr));
	hdr.name_len = (uint16_t)strlen(filename);
	hdr.original_size = file_size;
	huff_canonical_encode(&ct, hdr.code_lens);
	
	long hdr_pos = ftell(out);
	fwrite(&hdr, sizeof(hdr), 1, out);
	fwrite(filename, 1, hdr.name_len, out);
	
	BitWriter bw;
	bw_init(&bw, out);
	rewind(in);
	uint8_t *buf = malloc(READ_BUF_SIZE);
	if (!buf) return -1;
	
	size_t n;
	while ((n = fread(buf, 1, READ_BUF_SIZE, in)) > 0) {
		for (size_t i = 0; i < n; i++) {
			int sym = buf[i];
			bw_write(&bw, ct.code_val[sym], ct.code_len[sym]);
		}
	}
	free(buf);
	uint64_t valid_bits = bw.total_bits_written;
	bw_flush(&bw);
	
	long end_pos = ftell(out);
	uint64_t csize = (uint64_t)(end_pos - hdr_pos - (long)sizeof(hdr) - hdr.name_len);
	fseek(out, hdr_pos, SEEK_SET);
	hdr.compressed_size = csize;
	hdr.valid_bits = valid_bits;
	fwrite(&hdr, sizeof(hdr), 1, out);
	fseek(out, end_pos, SEEK_SET);
	
	return 0;
}

int compress_files(const char **input_files, int file_count,
				   const char *output_path)
{
	FILE *out = fopen(output_path, "wb");
	if (!out) { perror(output_path); return -1; }
	
	ArchiveHeader ahdr;
	memcpy(ahdr.magic, ARCHIVE_MAGIC, 4);
	ahdr.version = ARCHIVE_VERSION;
	ahdr.file_count = (uint32_t)file_count;
	fwrite(&ahdr, sizeof(ahdr), 1, out);
	
	int ret = 0;
	for (int i = 0; i < file_count; i++) {
		FILE *in = fopen(input_files[i], "rb");
		if (!in) {
			fprintf(stderr, "无法打开文件: %s\n", input_files[i]);
			ret = -1;
			continue;
		}
		const char *fname = strrchr(input_files[i], '/');
		if (!fname) fname = strrchr(input_files[i], '\\');
		fname = fname ? fname + 1 : input_files[i];
		
		if (compress_file_to_stream(in, fname, out) != 0) {
			fprintf(stderr, "压缩失败: %s\n", input_files[i]);
			ret = -1;
		}
		fclose(in);
		printf("  压缩: %s\n", input_files[i]);
	}
	fclose(out);
	return ret;
}
