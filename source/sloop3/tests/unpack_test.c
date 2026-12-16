/* SPDX-License-Identifier: GPL-3.0-only
 * 3.2: fw/unpack.c itself (the code that unpacks the firmware into RAM at the start) on the PC: the packed image
 * the build made gives back the RAM image, byte for byte; an image damaged anywhere is refused, or unpacks without
 * ever writing outside the RAM it was given (the sanitizers watch).   unpack_test RAM.PK RAM.BIN */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t *ram;
#define RAM_AT ((uintptr_t)ram)
static uint32_t image_size;
static void *scratch;
#define RAM_BYTES image_size
#define MODEL_AT scratch
#include "../fw/unpack.c"

/* Compare every model probability on both sides of the interval split
 * against the branch-based LZMA update, including normalization. */
static int test_bits(void)
{
    const uint8_t byte = 0x5a;
    const uint32_t ranges[] = {0x10000u, 0x00ffffffu, 0x01000000u, 0x83467493u, UINT32_MAX};
    for (unsigned i = 0; i < sizeof ranges / sizeof ranges[0]; ++i) {
        uint32_t range = ranges[i];
        unsigned shift = range < (1u << 24) ? 8 : 0;
        uint32_t full = range << shift;
        for (unsigned p = 1; p < 2048; ++p) {
            uint32_t split = (full >> 11) * p;
            uint32_t codes[] = {0, (split - 1) >> shift, split >> shift, range - 1};
            for (unsigned j = 0; j < 4; ++j) {
                Reader r = {&byte, &byte + 1, range, codes[j], 0};
                uint32_t code = (codes[j] << shift) | (shift ? byte : 0);
                unsigned expected = code >= split;
                Prob model = (Prob)p;
                if (bit(&r, &model) != expected || r.error ||
                    r.code != (expected ? code - split : code) ||
                    r.range != (expected ? full - split : split) ||
                    model != (expected ? p - (p >> 5) : p + ((2048 - p) >> 5)) ||
                    r.p != &byte + (shift != 0)) return 1;
            }
        }
    }
    puts("unpack: 40940 probability and range checks passed");
    return 0;
}

static uint8_t *load(const char *fn, long *n)
{
    FILE *f = fopen(fn, "rb"); if (!f) { printf("unpack: no %s\n", fn); exit(1); }
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)*n + 4096); memset(b, 0, (size_t)*n + 4096);
    if (fread(b, 1, (size_t)*n, f) != (size_t)*n) exit(1);
    fclose(f); return b;
}
int main(int argc, char **argv)
{
    if (argc < 3 || test_bits()) return 1;
    long np, nb; uint8_t *pk = load(argv[1], &np), *bin = load(argv[2], &nb);
    long len = (nb + 3) & ~3L; int fails = 0;
    image_size = (uint32_t)len;
    scratch = malloc(sizeof(Model));
    ram = malloc((size_t)len); memset(ram, 0xA5, (size_t)len);
    int r = xip_unpack(pk, pk + np);
    if (r || memcmp(ram, bin, (size_t)nb)) { printf("unpack: the image does not come back (%d)\n", r); fails++; }
    /* damaged: one bit changed at each of N places (the length and the sums too; one in four a byte's top bit, which
     * plain sums of the words let through when a match copied it); then cut short */
    int N = argc > 3 ? atoi(argv[3]) : 20000;
    uint32_t rs = 12345; int refused = 0, same = 0;
    for (int i = 0; i < N; i++) {
        rs = rs * 1664525u + 1013904223u; long at = i < 20 ? i : (long)((rs >> 3) % (uint32_t)np);
        uint8_t keep = pk[at]; pk[at] ^= (uint8_t)((i & 3) == 3 ? 0x80u : 1u << (rs >> 29));
        memset(ram, 0xA5, (size_t)len);
        r = xip_unpack(pk, pk + np);
        if (r) refused++; else if (!memcmp(ram, bin, (size_t)nb)) same++; else { printf("unpack: a damaged image (byte %ld) was accepted\n", at); fails++; }
        pk[at] = keep;
    }
    /* Also exercise the actual decoder with a damaged stream, bypassing
     * only the compressed checksum, with strict output bounds. */
    for (unsigned i = 0; i < 128; ++i) {
        rs = rs * 1664525u + 1013904223u;
        uint32_t bytes = ((uint32_t *)pk)[1];
        long at = 20 + rs % bytes;
        pk[at] ^= 0x80;
        memset(ram, 0xA5, (size_t)len);
        uint32_t *h = (uint32_t *)pk;
        uint32_t keep = h[4];
        h[4] = check(h + 5, (uint32_t)(np - 20) / 4, NULL);
        if (!xip_unpack(pk, pk + np) && memcmp(ram, bin, (size_t)nb)) fails++;
        h[4] = keep;
        pk[at] ^= 0x80;
        if (!decode(pk + 20, pk + 20 + (rs % bytes), ram, image_size, scratch)) fails++;
    }
    for (long cut = 0; cut < np; cut += np / 37 + 1) { memset(ram, 0xA5, (size_t)len); if (!xip_unpack(pk, pk + cut)) { printf("unpack: an image cut at %ld was accepted\n", cut); fails++; } }
    printf("unpack: %ld bytes back from %ld; %d damaged images: %d refused, %d harmless; %d failed\n", nb, np, N, refused, same, fails);
    free(pk); free(bin); free(ram); free(scratch);
    return fails != 0;
}
