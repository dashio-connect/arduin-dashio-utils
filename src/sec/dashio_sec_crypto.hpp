/*
 * Ported from esp-idf-dashio: sec/include/dashio_sec_crypto.hpp @ 586aa0c
 * Changes: none (moved beside the .cpp files).
 * Carry esp-idf-dashio changes across with DashioESP's extras/check_upstream.sh.
 */
/*
 * dashio_sec_crypto.hpp
 *
 * The cryptography the session security (dashio_security.cpp) and S2's keys (dashio_sec_keys.cpp) use, as plain
 * functions. They're the only crypto those files call, so a platform without mbedTLS supplies its own version of
 * these and copies the rest of sec/ unchanged. This library's version is sec_crypto_mbedtls.cpp; a build links
 * exactly one.
 *
 * Functions returning int give 0 on success, otherwise the crypto library's own error code (for the log).
 */

#ifndef DASHIO_SEC_CRYPTO_HPP
#define DASHIO_SEC_CRYPTO_HPP

#include <cstddef>
#include <cstdint>

constexpr size_t DASH_SEC_X25519_LEN = 32; // An X25519 key or shared secret: raw, little endian (RFC 7748)
constexpr size_t DASH_SEC_SHA256_LEN = 32;
constexpr size_t DASH_SEC_AES256_KEY_LEN = 32;

// Random bytes from a DRBG seeded once from the platform's entropy; safe from several tasks. False if it couldn't be
// seeded
bool dashSecRandom(uint8_t *out, size_t len);

// Wipes a buffer in a way the compiler can't drop
void dashSecZero(void *buf, size_t len);

// Base64 (RFC 4648, with padding). Encode writes a terminating NUL, so dst needs room for it; olen leaves it out.
// Decode checks the input. Both false if the input is invalid or dst too small.
bool dashSecBase64Encode(char *dst, size_t dstSize, size_t *olen, const uint8_t *src, size_t len);
bool dashSecBase64Decode(uint8_t *dst, size_t dstSize, size_t *olen, const char *src, size_t len);

// HKDF-SHA256 (RFC 5869): outLen bytes from the salt, the input key material and info
int dashSecHkdfSha256(const uint8_t *salt, size_t saltLen, const uint8_t *ikm, size_t ikmLen, const uint8_t *info,
                      size_t infoLen, uint8_t *out, size_t outLen);

// HMAC-SHA256
int dashSecHmacSha256(const uint8_t *key, size_t keyLen, const uint8_t *data, size_t dataLen,
                      uint8_t out[DASH_SEC_SHA256_LEN]);

// X25519: makes a key pair (or, for the test vectors, takes fixedPrivate, clamped as RFC 7748 decodes a scalar),
// gives its public key, and the shared secret with the peer's public key
int dashSecX25519(const uint8_t *fixedPrivate, const uint8_t peerPub[DASH_SEC_X25519_LEN],
                  uint8_t myPub[DASH_SEC_X25519_LEN], uint8_t shared[DASH_SEC_X25519_LEN]);

// AES-256-GCM in one call. Encrypt writes the ciphertext and the tag; decrypt checks the tag, and fails (non-zero)
// if it doesn't authenticate
int dashSecAesGcmEncrypt(const uint8_t key[DASH_SEC_AES256_KEY_LEN], const uint8_t *nonce, size_t nonceLen,
                         const uint8_t *aad, size_t aadLen, const uint8_t *in, size_t len, uint8_t *out, uint8_t *tag,
                         size_t tagLen);
int dashSecAesGcmDecrypt(const uint8_t key[DASH_SEC_AES256_KEY_LEN], const uint8_t *nonce, size_t nonceLen,
                         const uint8_t *aad, size_t aadLen, const uint8_t *tag, size_t tagLen, const uint8_t *in,
                         size_t len, uint8_t *out);

#endif
