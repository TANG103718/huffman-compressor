#include "decompress.h"
#include "huffman.h"
#include "bitio.h"
#include "archive.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#define MKDIR(p) mkdir(p, 0755)
#endif

#define WRITE_BUF_SIZE (1 << 20)

static HuffNode *rebuild_tree_from_lens(uint8_t lens[256])
{
	CanonicalTable ct;
	huff_canonical_decode(lens, &ct);
	
	HuffNode *root = calloc(1, sizeof(HuffNode));
	root->symbol = -1;
	
	for (int sym = 0; sym < ALPHABET_SIZE; sym++) {
		int len = ct.code_len[sym];
		if (len == 0) continue;
		uint32_t code = ct.code_val[sym];
		
		HuffNode *cur = root;
		for (int b = len - 1; b >= 0; b--) {
			int bit = (code >> b) & 1;
			if (bit == 0) {
				if (!cur->left) {
					cur->left = calloc(1, sizeof(HuffNode));
					cur->left->symbol = -1;
				}
				cur = cur->left;
			} else {
				if (!cur->right) {
					cur->right = calloc(1, sizeof(HuffNode));
					cur->right->symbol = -1;
				}
				cur = cur->right;
			}
		}
		cur->symbol = sym;
	}
	return root;
}

static void free_tree(HuffNode *root)
{
	if (!root) return;
	free_tree(root->left);
	free_tree(root->right);
	free(root);
}

static int decode_file(BitReader *br, uint8_t lens[256],
					   uint64_t original_size, FILE *out)
{
	HuffNode *root = rebuild_tree_from_lens(lens);
	if (!root) return -1;
	
	uint8_t *wbuf = malloc(WRITE_BUF_SIZE);
	if (!wbuf) {
		free_tree(root);
		return -1;
	}
	
	int wpos = 0;
	uint64_t decoded = 0;
	
	while (decoded < original_size) {
		HuffNode *cur = root;
		while (cur->symbol < 0) {
			int bit = br_read1(br);
			if (bit < 0) {
				free_tree(root);
				free(wbuf);
				return -1;
			}
			cur = (bit == 0) ? cur->left : cur->right;
			if (!cur) {
				free_tree(root);
				free(wbuf);
				return -1;
			}
		}
		wbuf[wpos++] = (uint8_t)cur->symbol;
		decoded++;
		
		if (wpos == WRITE_BUF_SIZE) {
			fwrite(wbuf, 1, wpos, out);
			wpos = 0;
		}
	}
	
	if (wpos > 0) {
		fwrite(wbuf, 1, wpos, out);
	}
	
	free_tree(root);
	free(wbuf);
	return 0;
}

int decompress_stream(FILE *in, const char *output_dir)
{
	ArchiveHeader ahdr;
	if (fread(&ahdr, sizeof(ahdr), 1, in) != 1) return -1;
	if (memcmp(ahdr.magic, ARCHIVE_MAGIC, 4) != 0) {
		fprintf(stderr, "错误：非法归档格式\n");
		return -1;
	}
	
	if (output_dir && output_dir[0]) {
		MKDIR(output_dir);
	}
	
	uint32_t file_count = ahdr.file_count;
	int ret = 0;
	
	for (uint32_t fi = 0; fi < file_count; fi++) {
		FileEntryHeader hdr;
		if (fread(&hdr, sizeof(hdr), 1, in) != 1) {
			ret = -1;
			break;
		}
		
		char fname[512] = {0};
		if (hdr.name_len >= sizeof(fname)) {
			ret = -1;
			break;
		}
		if (fread(fname, 1, hdr.name_len, in) != hdr.name_len) {
			ret = -1;
			break;
		}
		fname[hdr.name_len] = '\0';
		
		char outpath[1024];
		if (output_dir && output_dir[0]) {
			snprintf(outpath, sizeof(outpath), "%s/%s", output_dir, fname);
		} else {
			snprintf(outpath, sizeof(outpath), "%s", fname);
		}
		
		FILE *out = fopen(outpath, "wb");
		if (!out) {
			perror(outpath);
			fseek(in, (long)hdr.compressed_size, SEEK_CUR);
			ret = -1;
			continue;
		}
		
		BitReader br;
		br_init(&br, in, hdr.valid_bits);
		
		if (decode_file(&br, hdr.code_lens, hdr.original_size, out) != 0) {
			fprintf(stderr, "解码失败: %s\n", fname);
			ret = -1;
		}
		
		fclose(out);
		
		uint64_t bytes_read = (br.total_bits_read + 7) / 8;
		if (bytes_read < hdr.compressed_size) {
			fseek(in, hdr.compressed_size - bytes_read, SEEK_CUR);
		}
		
		printf("  解压: %s\n", outpath);
	}
	return ret;
}
