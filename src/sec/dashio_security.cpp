/*
 * Ported from esp-idf-dashio: sec/dashio_security.cpp @ 82359cb
 * Changes: wrapped in #if !defined(ARDUINO) || defined(ARDUINO_ARCH_ESP32) || ((defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_MBED) || defined(ARDUINO_UNOR4_WIFI)) && __has_include("DashioGeneric.h")): the shared Dashio library builds for every board, and only these have the crypto (DashioESP's sec/sec_crypto_mbedtls.cpp; on the Pico, DashioGeneric's sec/sec_crypto_bearssl.cpp, on the Arduino Mbed core its sec/sec_crypto_mbedtls.cpp, each with its esp_log.h, so only when the sketch uses DashioGeneric); otherwise none.
 *          The ENC counter is written by appendCounter() rather than std::to_string(), and the replay warning prints
 *          it the same way: newlib-nano's printf (the UNO R4 WiFi's core) has no %llu, which std::to_string(uint64_t)
 *          uses, so every counter went out as "lu" and no ENC decrypted (to carry back to esp-idf-dashio).
 * Carry esp-idf-dashio changes across with DashioESP's extras/check_upstream.sh.
 */
#if !defined(ARDUINO) || defined(ARDUINO_ARCH_ESP32) || ((defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_MBED) || defined(ARDUINO_UNOR4_WIFI)) && __has_include("DashioGeneric.h")) // the host tests, or a board with the crypto

/*
 * dashio_security.cpp
 *
 * DashIO session security, the device (responder) side: zephyr-dashio's src/security/dashio_security.c. Its crypto
 * is reached only through dashio_sec_crypto.hpp (sec_crypto_mbedtls.cpp here), so the file needs no crypto library.
 * Wire compatible with the Dash app on BLE and TCP. See dashio_security.hpp, and docs/security.md.
 */

#include "dashio_security.hpp"

#include <cerrno>
#include <cstring>
#include <vector>

#include "dashio_sec_crypto.hpp"
#include "dashio_sec_lock.hpp"
#include "esp_log.h"

namespace {

const char *TAG_SEC = "DashSec";

constexpr size_t GCM_TAG_LEN = 16;
constexpr size_t GCM_NONCE_LEN = 12;
constexpr size_t CONFIRM_TAG_LEN = 32;
constexpr size_t MAX_PASSWORD_LEN = 64;
constexpr size_t MAX_COUNTER_DIGITS = 20; // UINT64_MAX

const char INFO_INIT_TO_RESP[] = "dash-initiator-to-responder";
const char INFO_RESP_TO_INIT[] = "dash-responder-to-initiator";
const char INFO_CONFIRM[] = "dash-key-confirmation";

static_assert(DASH_SEC_PUB_KEY_LEN == DASH_SEC_X25519_LEN, "X25519 public keys are 32 bytes");
static_assert(DASH_SEC_KEY_LEN == DASH_SEC_AES256_KEY_LEN, "the session keys are AES-256 keys");
static_assert(CONFIRM_TAG_LEN == DASH_SEC_SHA256_LEN, "the confirmation tag is an HMAC-SHA256");

void zero(void *buf, size_t len) {
    dashSecZero(buf, len);
}

// Base64 that must give exactly expectedLen bytes
bool b64DecodeExact(uint8_t *dst, size_t expectedLen, const std::string &src) {
    size_t olen = 0;
    return dashSecBase64Decode(dst, expectedLen, &olen, src.data(), src.size()) && (olen == expectedLen);
}

void b64Append(std::string &out, const uint8_t *src, size_t len) {
    if (len == 0) {
        return;
    }
    size_t olen = 0;
    size_t start = out.size();
    out.resize(start + ((len + 2) / 3) * 4 + 1);
    dashSecBase64Encode(&out[start], out.size() - start, &olen, src, len);
    out.resize(start + olen);
}

int hkdfSha256(const uint8_t *salt, size_t saltLen, const uint8_t *ikm, size_t ikmLen, const char *info,
               uint8_t out[DASH_SEC_KEY_LEN]) {
    int ret = dashSecHkdfSha256(salt, saltLen, ikm, ikmLen, (const uint8_t *)info, strlen(info), out, DASH_SEC_KEY_LEN);
    if (ret != 0) {
        ESP_LOGE(TAG_SEC, "HKDF failed: -0x%04x", (unsigned int)-ret);
        return -EIO;
    }
    return 0;
}

// Make (or, for the test vectors, take) an X25519 key pair, and the shared secret with the peer's public key.
// Both keys and the secret are raw 32 bytes, little endian, as RFC 7748 and the Dash app have them.
int x25519Exchange(const uint8_t *fixedPrivate, const uint8_t peerPub[DASH_SEC_PUB_KEY_LEN],
                   uint8_t myPub[DASH_SEC_PUB_KEY_LEN], uint8_t shared[32]) {
    int ret = dashSecX25519(fixedPrivate, peerPub, myPub, shared);
    if (ret != 0) {
        ESP_LOGE(TAG_SEC, "X25519 exchange failed: -0x%04x", (unsigned int)-ret);
        return -EIO;
    }
    return 0;
}

// The responder's keys: tx, rx and the confirmation key, from the shared secret and a password
int deriveSessionKeys(const DashSecSession &s, const uint8_t *password, size_t passwordLen,
                      uint8_t txKey[DASH_SEC_KEY_LEN], uint8_t rxKey[DASH_SEC_KEY_LEN],
                      uint8_t confirmKey[DASH_SEC_KEY_LEN]) {
    if (passwordLen > MAX_PASSWORD_LEN) {
        return -EINVAL;
    }
    uint8_t salt[2 * DASH_SEC_NONCE_LEN];
    uint8_t ikm[sizeof(s.shared) + MAX_PASSWORD_LEN];
    memcpy(salt, s.initiatorNonce, DASH_SEC_NONCE_LEN);
    memcpy(salt + DASH_SEC_NONCE_LEN, s.responderNonce, DASH_SEC_NONCE_LEN);
    memcpy(ikm, s.shared, sizeof(s.shared));
    if (passwordLen > 0) {
        memcpy(ikm + sizeof(s.shared), password, passwordLen);
    }
    size_t ikmLen = sizeof(s.shared) + passwordLen;

    // The responder receives with the initiator-to-responder key and sends with the other
    int ret = hkdfSha256(salt, sizeof(salt), ikm, ikmLen, INFO_INIT_TO_RESP, rxKey);
    if (ret == 0) {
        ret = hkdfSha256(salt, sizeof(salt), ikm, ikmLen, INFO_RESP_TO_INIT, txKey);
    }
    if (ret == 0) {
        ret = hkdfSha256(salt, sizeof(salt), ikm, ikmLen, INFO_CONFIRM, confirmKey);
    }
    zero(ikm, sizeof(ikm));
    return ret;
}

void sessionReset(DashSecSession &s) {
    zero(&s, sizeof(s));
    s.authState = DashSecAuth::NOT_AUTH;
}

// Forget the handshake: its keys and secrets, not the keys in use
void handshakeReset(DashSecSession &s) {
    zero(s.initiatorPub, sizeof(s.initiatorPub));
    zero(s.responderPub, sizeof(s.responderPub));
    zero(s.initiatorNonce, sizeof(s.initiatorNonce));
    zero(s.responderNonce, sizeof(s.responderNonce));
    zero(s.nextTxKey, sizeof(s.nextTxKey));
    zero(s.nextRxKey, sizeof(s.nextRxKey));
    zero(s.confirmKey, sizeof(s.confirmKey));
    zero(s.shared, sizeof(s.shared));
    s.handshake = false;
}

// The handshake's keys from now on, each direction's counter from 0
void useNextKeys(DashSecSession &s) {
    memcpy(s.txKey, s.nextTxKey, DASH_SEC_KEY_LEN);
    memcpy(s.rxKey, s.nextRxKey, DASH_SEC_KEY_LEN);
    s.txCounter = 0;
    s.rxCounter = 0;
    s.keysReady = true;
    s.rekeying = false;
}

// Call with the session lock held
int responderConnectLocked(DashSecSession &s, const std::string &nonceB64, const std::string &pubB64,
                           const uint8_t *password, size_t passwordLen, bool keep, const uint8_t *fixedPrivate,
                           const uint8_t *fixedNonce, std::string &outNonceB64, std::string &outPubB64) {
    keep = keep && (s.authState == DashSecAuth::AUTHENTICATED);
    if (keep) {
        handshakeReset(s);
    } else {
        sessionReset(s);
    }

    int ret = 0;
    if ((nonceB64.size() != DASH_SEC_NONCE_B64_LEN) || (pubB64.size() != DASH_SEC_PUB_KEY_B64_LEN) ||
        (passwordLen > MAX_PASSWORD_LEN) || !b64DecodeExact(s.initiatorNonce, DASH_SEC_NONCE_LEN, nonceB64) ||
        !b64DecodeExact(s.initiatorPub, DASH_SEC_PUB_KEY_LEN, pubB64)) {
        ret = -EINVAL;
    }
    if (ret == 0) {
        if (fixedNonce != nullptr) {
            memcpy(s.responderNonce, fixedNonce, DASH_SEC_NONCE_LEN);
        } else if (!dashSecRandom(s.responderNonce, DASH_SEC_NONCE_LEN)) {
            ret = -EIO;
        }
    }
    if (ret == 0) { // The shared secret is kept until the tag, so other passwords can be tried (verifyTag)
        ret = x25519Exchange(fixedPrivate, s.initiatorPub, s.responderPub, s.shared);
    }
    if (ret == 0) {
        ret = deriveSessionKeys(s, password, passwordLen, s.nextTxKey, s.nextRxKey, s.confirmKey);
    }
    if (ret == 0) {
        outNonceB64.clear();
        outPubB64.clear();
        b64Append(outNonceB64, s.responderNonce, DASH_SEC_NONCE_LEN);
        b64Append(outPubB64, s.responderPub, DASH_SEC_PUB_KEY_LEN);
        s.handshake = true;
        if (keep) {
            s.rekeying = true; // The keys in use stay until the tag verifies
        } else {
            useNextKeys(s); // BLE: an ENC may come before the tag
        }
    } else {
        sessionReset(s); // Even a kept session: a bad CONNECT ends it
    }
    return ret;
}

// Constant time check of a confirmation tag against a confirmation key
bool tagMatches(const DashSecSession &s, const uint8_t confirmKey[DASH_SEC_KEY_LEN],
                const uint8_t tag[CONFIRM_TAG_LEN]) {
    uint8_t transcript[2 * DASH_SEC_PUB_KEY_LEN + 2 * DASH_SEC_NONCE_LEN];
    uint8_t expected[CONFIRM_TAG_LEN];
    // Both public keys, then both nonces, the initiator's first
    memcpy(transcript, s.initiatorPub, DASH_SEC_PUB_KEY_LEN);
    memcpy(transcript + DASH_SEC_PUB_KEY_LEN, s.responderPub, DASH_SEC_PUB_KEY_LEN);
    memcpy(transcript + 2 * DASH_SEC_PUB_KEY_LEN, s.initiatorNonce, DASH_SEC_NONCE_LEN);
    memcpy(transcript + 2 * DASH_SEC_PUB_KEY_LEN + DASH_SEC_NONCE_LEN, s.responderNonce, DASH_SEC_NONCE_LEN);

    bool ok = false;
    if (dashSecHmacSha256(confirmKey, DASH_SEC_KEY_LEN, transcript, sizeof(transcript), expected) == 0) {
        uint8_t diff = 0;
        for (size_t i = 0; i < CONFIRM_TAG_LEN; i++) {
            diff |= expected[i] ^ tag[i];
        }
        ok = (diff == 0);
    }
    zero(expected, sizeof(expected));
    return ok;
}

void buildGcmNonce(uint8_t nonce[GCM_NONCE_LEN], uint64_t counter) {
    memset(nonce, 0, 4);
    for (int i = 0; i < 8; i++) {
        nonce[4 + i] = (uint8_t)(counter >> (8 * (7 - i)));
    }
}

// AES-256-GCM in one call. ENCRYPT: in is the plaintext, tag is written. DECRYPT: in is the ciphertext, tag checked
int gcm(bool encrypt, const uint8_t key[DASH_SEC_KEY_LEN], uint64_t counter, const std::string &aad,
        const uint8_t *in, size_t len, uint8_t *out, uint8_t tag[GCM_TAG_LEN]) {
    uint8_t nonce[GCM_NONCE_LEN];
    buildGcmNonce(nonce, counter);
    if (encrypt) {
        return dashSecAesGcmEncrypt(key, nonce, sizeof(nonce), (const uint8_t *)aad.data(), aad.size(), in, len, out,
                                    tag, GCM_TAG_LEN);
    }
    return dashSecAesGcmDecrypt(key, nonce, sizeof(nonce), (const uint8_t *)aad.data(), aad.size(), tag, GCM_TAG_LEN,
                                in, len, out);
}

std::string buildAad(const char *deviceID, size_t idLen) {
    std::string aad = "\t";
    aad.append(deviceID, idLen);
    aad += "\tENC\t\n";
    return aad;
}

// The counter in decimal, without printf (newlib-nano's has no %llu)
void appendCounter(std::string &out, uint64_t counter) {
    char digits[MAX_COUNTER_DIGITS + 1];
    size_t n = 0;
    do {
        digits[n++] = (char)('0' + (counter % 10));
        counter /= 10;
    } while ((counter > 0) && (n < sizeof(digits)));
    while (n > 0) {
        out += digits[--n];
    }
}

bool parseCounter(const std::string &str, uint64_t &counter) {
    if (str.empty() || (str.size() > MAX_COUNTER_DIGITS)) {
        return false;
    }
    uint64_t value = 0;
    for (char c : str) {
        if ((c < '0') || (c > '9')) {
            return false;
        }
        uint64_t digit = (uint64_t)(c - '0');
        if (value > (UINT64_MAX - digit) / 10) {
            return false;
        }
        value = value * 10 + digit;
    }
    counter = value;
    return true;
}

} // namespace

void DashSecSession::reset() {
    DashSecLockGuard lock(DashSecLockId::session);
    sessionReset(*this);
}

int DashSecSession::responderConnect(const std::string &nonceB64, const std::string &pubB64, const uint8_t *password,
                                     size_t passwordLen, bool keep, std::string &outNonceB64,
                                     std::string &outPubB64) {
    DashSecLockGuard lock(DashSecLockId::session);
    return responderConnectLocked(*this, nonceB64, pubB64, password, passwordLen, keep, nullptr, nullptr,
                                  outNonceB64, outPubB64);
}

int DashSecSession::responderConnectFixed(const std::string &nonceB64, const std::string &pubB64,
                                          const uint8_t *password, size_t passwordLen, bool keep,
                                          const uint8_t privateKey[32], const uint8_t nonce[DASH_SEC_NONCE_LEN],
                                          std::string &outNonceB64, std::string &outPubB64) {
    DashSecLockGuard lock(DashSecLockId::session);
    return responderConnectLocked(*this, nonceB64, pubB64, password, passwordLen, keep, privateKey, nonce,
                                  outNonceB64, outPubB64);
}

bool DashSecSession::verifyTag(const std::string &tagB64, const DashSecPassword *alts, size_t numAlts) {
    DashSecLockGuard lock(DashSecLockId::session);
    uint8_t tag[CONFIRM_TAG_LEN];
    bool ok = false;
    bool alt = false;

    // A repeated tag after the handshake is checked again, as BLE always did
    if ((handshake || (authState == DashSecAuth::AUTHENTICATED)) && (tagB64.size() == DASH_SEC_TAG_B64_LEN) &&
        b64DecodeExact(tag, sizeof(tag), tagB64)) {
        ok = tagMatches(*this, confirmKey, tag);

        // Other passwords only during the handshake: the shared secret goes after it
        for (size_t i = 0; !ok && handshake && (alts != nullptr) && (i < numAlts); i++) {
            uint8_t tx[DASH_SEC_KEY_LEN], rx[DASH_SEC_KEY_LEN], confirm[DASH_SEC_KEY_LEN];
            if ((deriveSessionKeys(*this, alts[i].password, alts[i].len, tx, rx, confirm) == 0) &&
                tagMatches(*this, confirm, tag)) {
                memcpy(nextTxKey, tx, DASH_SEC_KEY_LEN);
                memcpy(nextRxKey, rx, DASH_SEC_KEY_LEN);
                memcpy(confirmKey, confirm, DASH_SEC_KEY_LEN);
                ok = true;
                alt = true;
            }
            zero(tx, sizeof(tx));
            zero(rx, sizeof(rx));
            zero(confirm, sizeof(confirm));
        }
    }

    if (ok) {
        // A new session (BLE) already uses the keys, unless another password matched; a kept one (TCP's rekey)
        // switches to them here
        if (alt || rekeying) {
            useNextKeys(*this);
        }
        // The secret and the next keys are no longer needed; the transcript and confirmation key stay, for a
        // repeated tag
        zero(shared, sizeof(shared));
        zero(nextTxKey, sizeof(nextTxKey));
        zero(nextRxKey, sizeof(nextRxKey));
        handshake = false;
        authState = DashSecAuth::AUTHENTICATED;
    } else {
        sessionReset(*this);
        authState = DashSecAuth::AUTH_FAIL;
    }
    zero(tag, sizeof(tag));
    return ok;
}

bool DashSecSession::isAuthenticated() const {
    DashSecLockGuard lock(DashSecLockId::session);
    return authState == DashSecAuth::AUTHENTICATED;
}

bool DashSecSession::hasKeys() const {
    DashSecLockGuard lock(DashSecLockId::session);
    return keysReady;
}

int DashSecSession::encryptMessage(const char *message, size_t len, size_t maxPlaintext, std::string &out) {
    // Split "\t<id>\t<rest>\n"
    if ((message == nullptr) || (len < 2) || (message[0] != '\t')) {
        return -EINVAL;
    }
    const char *id = message + 1;
    const char *idEnd = static_cast<const char *>(memchr(id, '\t', len - 1));
    if (idEnd == nullptr) {
        return -EINVAL;
    }
    size_t idLen = idEnd - id;
    const char *rest = idEnd + 1;
    size_t restLen = len - (rest - message);
    if ((restLen > 0) && (rest[restLen - 1] == '\n')) {
        restLen--;
    }
    if (restLen > maxPlaintext) {
        return -EMSGSIZE;
    }

    std::string aad = buildAad(id, idLen);
    std::vector<uint8_t> cipher(restLen > 0 ? restLen : 1);
    uint8_t tag[GCM_TAG_LEN];
    uint64_t counter;
    {
        DashSecLockGuard lock(DashSecLockId::session);
        if (!keysReady) {
            return -ENOTCONN;
        }
        counter = txCounter;
        if (gcm(true, txKey, counter, aad, (const uint8_t *)rest, restLen, cipher.data(), tag) != 0) {
            ESP_LOGE(TAG_SEC, "GCM encrypt failed");
            return -EIO;
        }
        txCounter++;
    }

    // "\t<id>\tENC\t" + counter + "\t" + tag + "\t" + cipher + "\n"
    out.clear();
    out.reserve(aad.size() + 24 + 26 + ((restLen + 2) / 3) * 4);
    out.append(aad, 0, aad.size() - 1); // Without the AAD's newline
    appendCounter(out, counter);
    out += '\t';
    b64Append(out, tag, GCM_TAG_LEN);
    out += '\t';
    b64Append(out, cipher.data(), restLen);
    out += '\n';
    zero(cipher.data(), cipher.size());
    return 0;
}

int DashSecSession::decryptMessage(const std::string &deviceID, const std::string &counterStr,
                                   const std::string &gcmTagB64, const std::string &cipherB64, size_t maxPlaintext,
                                   std::string &out) {
    uint64_t counter;
    uint8_t tag[GCM_TAG_LEN];
    if (!parseCounter(counterStr, counter) || (gcmTagB64.size() != DASH_SEC_GCM_TAG_B64_LEN) ||
        !b64DecodeExact(tag, GCM_TAG_LEN, gcmTagB64)) {
        return -EINVAL;
    }
    size_t cipherLen = 0;
    std::vector<uint8_t> cipher;
    if (!cipherB64.empty()) {
        if (cipherB64.size() / 4 * 3 > maxPlaintext + 3) { // Before decoding it: an upper bound
            return -EMSGSIZE;
        }
        cipher.resize(cipherB64.size() / 4 * 3 + 3);
        if (!dashSecBase64Decode(cipher.data(), cipher.size(), &cipherLen, cipherB64.data(), cipherB64.size())) {
            return -EINVAL;
        }
        if (cipherLen > maxPlaintext) {
            return -EMSGSIZE;
        }
    }

    std::string aad = buildAad(deviceID.data(), deviceID.size());
    std::string plain(cipherLen, '\0');
    int ret;
    {
        DashSecLockGuard lock(DashSecLockId::session);
        if (!keysReady) {
            ret = -ENOTCONN;
        } else if (counter < rxCounter) {
            std::string counters;
            appendCounter(counters, counter);
            counters += " < ";
            appendCounter(counters, rxCounter);
            ESP_LOGW(TAG_SEC, "ENC replay refused: counter %s", counters.c_str());
            ret = -EALREADY;
        } else {
            ret = (gcm(false, rxKey, counter, aad, cipher.data(), cipherLen, (uint8_t *)&plain[0], tag) == 0) ? 0
                                                                                                             : -EBADMSG;
            if (ret == 0) {
                rxCounter = counter + 1;
            }
        }
    }
    if (ret == 0) {
        out.clear();
        out.reserve(deviceID.size() + cipherLen + 3);
        out += '\t';
        out += deviceID;
        out += '\t';
        out += plain;
        out += '\n';
    }
    if (!cipher.empty()) {
        zero(cipher.data(), cipher.size());
    }
    if (!plain.empty()) {
        zero(&plain[0], plain.size());
    }
    return ret;
}

// ---- TCP's rules ----

std::string dashSecMessageControl(const char *message, size_t len) {
    if ((len < 2) || (message[0] != '\t')) {
        return "";
    }
    const char *id = static_cast<const char *>(memchr(message + 1, '\t', len - 1));
    if (id == nullptr) { // "\tWHO\n" has no device ID
        const char *end = static_cast<const char *>(memchr(message + 1, '\n', len - 1));
        return std::string(message + 1, (end != nullptr) ? (size_t)(end - message - 1) : len - 1);
    }
    const char *start = id + 1;
    const char *end = start;
    while ((end < message + len) && (*end != '\t') && (*end != '\n')) {
        end++;
    }
    return std::string(start, end - start);
}

DashSecTcpAction dashSecTcpIncoming(const std::string &control) {
    if (control == "WHO") {
        return DashSecTcpAction::HANDLE;
    } else if (control == "CONNECT") {
        return DashSecTcpAction::CONNECT;
    } else if (control == "SEC") {
        return DashSecTcpAction::SEC;
    } else if (control == "ENC") {
        return DashSecTcpAction::DECRYPT;
    }
    return DashSecTcpAction::DROP;
}

bool dashSecTcpDecryptedAllowed(const std::string &control) {
    return (control != "CONNECT") && (control != "SEC") && (control != "ENC");
}

std::string dashSecTcpOutgoing(DashSecSession &session, const std::string &messages, size_t maxPlaintext,
                               int *skipped) {
    std::string out;
    std::string encrypted;
    bool authenticated = session.isAuthenticated();
    size_t start = 0;
    while (start < messages.size()) {
        size_t end = messages.find('\n', start);
        size_t len = ((end == std::string::npos) ? messages.size() : end + 1) - start;
        const char *message = messages.data() + start;
        if (authenticated) {
            if (session.encryptMessage(message, len, maxPlaintext, encrypted) == 0) {
                out += encrypted;
            } else if (skipped != nullptr) {
                (*skipped)++;
            }
        } else if (dashSecMessageControl(message, len) == "WHO") { // The security level, before the handshake
            out.append(message, len);
        }
        start += len;
    }
    if (!encrypted.empty()) {
        zero(&encrypted[0], encrypted.size());
    }
    return out;
}

#endif // !ARDUINO || ARDUINO_ARCH_ESP32 || (ARDUINO_ARCH_RP2040 && DashioGeneric)
