#ifndef TOUR_CRYPTO_H
#define TOUR_CRYPTO_H
#include <stddef.h>
void *input_new(const unsigned char salt[32]);
void input_add(void *ctx, const unsigned char *data, size_t len);
void input_end(void *ctx, unsigned char digest[32], unsigned char key[32]);
int open_rom(const unsigned char key[32], const unsigned char header[52],
             const unsigned char *data, const unsigned char tag[16], unsigned char *dst, size_t len);
void hash_rom(const unsigned char *data, size_t len, unsigned char digest[32]);
#endif
