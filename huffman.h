#ifndef HUFFMAN_H
#define HUFFMAN_H

#include <stdint.h>
#include <stddef.h>

#define ALPHABET_SIZE 256
#define MAX_CODE_LEN  64

typedef struct HuffNode {
	uint64_t freq;
	int      symbol;
	struct HuffNode *left;
	struct HuffNode *right;
} HuffNode;

typedef struct {
	uint64_t bits;
	int      len;
} HuffCode;

typedef struct {
	int      code_len[ALPHABET_SIZE];
	uint32_t code_val[ALPHABET_SIZE];
	uint16_t fast_sym[1 << 15];
	uint8_t  fast_len[1 << 15];
} CanonicalTable;

HuffNode *huff_build_tree(uint64_t freq[ALPHABET_SIZE]);
void huff_build_codes(HuffNode *root, HuffCode codes[ALPHABET_SIZE]);
void huff_free_tree(HuffNode *root);
void huff_to_canonical(HuffCode codes[ALPHABET_SIZE], CanonicalTable *ct);
void huff_canonical_encode(CanonicalTable *ct, uint8_t *out_lens);
void huff_canonical_decode(uint8_t *in_lens, CanonicalTable *ct);

#endif
