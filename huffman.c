#include "huffman.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
	HuffNode **data;
	int        size;
	int        capacity;
} MinHeap;

static MinHeap *heap_create(int cap)
{
	MinHeap *h = malloc(sizeof(MinHeap));
	h->data = malloc(sizeof(HuffNode*) * cap);
	h->size = 0;
	h->capacity = cap;
	return h;
}

static void heap_push(MinHeap *h, HuffNode *node)
{
	int i = h->size++;
	h->data[i] = node;
	while (i > 0) {
		int parent = (i - 1) / 2;
		if (h->data[parent]->freq <= h->data[i]->freq) break;
		HuffNode *tmp = h->data[parent];
		h->data[parent] = h->data[i];
		h->data[i] = tmp;
		i = parent;
	}
}

static HuffNode *heap_pop(MinHeap *h)
{
	HuffNode *top = h->data[0];
	h->data[0] = h->data[--h->size];
	int i = 0;
	for (;;) {
		int l = 2*i+1, r = 2*i+2, smallest = i;
		if (l < h->size && h->data[l]->freq < h->data[smallest]->freq)
			smallest = l;
		if (r < h->size && h->data[r]->freq < h->data[smallest]->freq)
			smallest = r;
		if (smallest == i) break;
		HuffNode *tmp = h->data[i];
		h->data[i] = h->data[smallest];
		h->data[smallest] = tmp;
		i = smallest;
	}
	return top;
}

static HuffNode *new_node(int symbol, uint64_t freq)
{
	HuffNode *n = calloc(1, sizeof(HuffNode));
	n->symbol = symbol;
	n->freq = freq;
	return n;
}

HuffNode *huff_build_tree(uint64_t freq[ALPHABET_SIZE])
{
	MinHeap *heap = heap_create(ALPHABET_SIZE * 2);
	int nonzero = 0;
	for (int i = 0; i < ALPHABET_SIZE; i++) {
		if (freq[i] > 0) {
			heap_push(heap, new_node(i, freq[i]));
			nonzero++;
		}
	}
	if (nonzero == 1) {
		heap_push(heap, new_node(-1, 0));
	}
	if (nonzero == 0) {
		free(heap->data);
		free(heap);
		return NULL;
	}
	while (heap->size > 1) {
		HuffNode *a = heap_pop(heap);
		HuffNode *b = heap_pop(heap);
		HuffNode *p = new_node(-1, a->freq + b->freq);
		p->left = a;
		p->right = b;
		heap_push(heap, p);
	}
	HuffNode *root = heap_pop(heap);
	free(heap->data);
	free(heap);
	return root;
}

static void dfs(HuffNode *node, HuffCode codes[ALPHABET_SIZE],
				uint64_t bits, int depth)
{
	if (!node) return;
	if (node->symbol >= 0) {
		codes[node->symbol].bits = bits;
		codes[node->symbol].len = depth ? depth : 1;
		return;
	}
	dfs(node->left, codes, (bits << 1) | 0, depth + 1);
	dfs(node->right, codes, (bits << 1) | 1, depth + 1);
}

void huff_build_codes(HuffNode *root, HuffCode codes[ALPHABET_SIZE])
{
	memset(codes, 0, sizeof(HuffCode) * ALPHABET_SIZE);
	dfs(root, codes, 0, 0);
}

void huff_free_tree(HuffNode *root)
{
	if (!root) return;
	huff_free_tree(root->left);
	huff_free_tree(root->right);
	free(root);
}

void huff_to_canonical(HuffCode codes[ALPHABET_SIZE], CanonicalTable *ct)
{
	int lens[ALPHABET_SIZE];
	for (int i = 0; i < ALPHABET_SIZE; i++)
		lens[i] = codes[i].len;
	
	int order[ALPHABET_SIZE];
	for (int i = 0; i < ALPHABET_SIZE; i++) order[i] = i;
	for (int i = 1; i < ALPHABET_SIZE; i++) {
		int key = order[i], j = i - 1;
		while (j >= 0 && (lens[order[j]] == 0 ||
						  (lens[order[j]] > lens[key] && lens[key] != 0))) {
			order[j+1] = order[j];
			j--;
		}
		order[j+1] = key;
	}
	
	memset(ct, 0, sizeof(CanonicalTable));
	uint32_t code = 0;
	int prev_len = 0;
	for (int i = 0; i < ALPHABET_SIZE; i++) {
		int sym = order[i];
		int len = lens[sym];
		if (len == 0) continue;
		if (prev_len && len > prev_len)
			code <<= (len - prev_len);
		ct->code_len[sym] = len;
		ct->code_val[sym] = code;
		code++;
		prev_len = len;
	}
	
	memset(ct->fast_len, 0, sizeof(ct->fast_len));
	for (int sym = 0; sym < ALPHABET_SIZE; sym++) {
		int len = ct->code_len[sym];
		if (len == 0 || len > 15) continue;
		uint32_t base = ct->code_val[sym] << (15 - len);
		uint32_t span = 1u << (15 - len);
		for (uint32_t k = 0; k < span; k++) {
			ct->fast_sym[base + k] = (uint16_t)sym;
			ct->fast_len[base + k] = (uint8_t)len;
		}
	}
}

void huff_canonical_encode(CanonicalTable *ct, uint8_t *out_lens)
{
	for (int i = 0; i < ALPHABET_SIZE; i++)
		out_lens[i] = (uint8_t)ct->code_len[i];
}

void huff_canonical_decode(uint8_t *in_lens, CanonicalTable *ct)
{
	HuffCode tmp[ALPHABET_SIZE];
	memset(tmp, 0, sizeof(tmp));
	for (int i = 0; i < ALPHABET_SIZE; i++)
		tmp[i].len = in_lens[i];
	huff_to_canonical(tmp, ct);
}
