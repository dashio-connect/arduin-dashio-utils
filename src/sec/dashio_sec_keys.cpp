/*
 * Ported from esp-idf-dashio: sec/dashio_sec_keys.cpp @ 82359cb
 * Changes: wrapped in #if !defined(ARDUINO) || defined(ARDUINO_ARCH_ESP32) || ((defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_MBED) || defined(ARDUINO_UNOR4_WIFI)) && __has_include("DashioGeneric.h")): the shared Dashio library builds for every board, and only these have the crypto (DashioESP's sec/sec_crypto_mbedtls.cpp; on the Pico, DashioGeneric's sec/sec_crypto_bearssl.cpp, on the Arduino Mbed core its sec/sec_crypto_mbedtls.cpp, each with its esp_log.h, so only when the sketch uses DashioGeneric); otherwise none.
 * Carry esp-idf-dashio changes across with DashioESP's extras/check_upstream.sh.
 */
#if !defined(ARDUINO) || defined(ARDUINO_ARCH_ESP32) || ((defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_MBED) || defined(ARDUINO_UNOR4_WIFI)) && __has_include("DashioGeneric.h")) // the host tests, or a board with the crypto

/*
 * dashio_sec_keys.cpp
 *
 * S2's per-device keys, through the Dash server. See dashio_sec_keys.hpp and docs/security.md.
 */

#include "dashio_sec_keys.hpp"
#include "dashio_sec_crypto.hpp"
#include "dashio_sec_lock.hpp"

#include <cstring>

#include "esp_log.h"

namespace {

const char *TAG_KEYS = "DashSecKeys";
constexpr uint32_t KEYSTORE_VERSION = 1;
constexpr size_t KEY_RANDOM_BYTES = 32;

// Saved as one blob, so a change is made in one step
struct KeyStoreData {
    uint32_t version;
    char current[DASH_SEC_KEY_STR_LEN + 1];
    char previous[DASH_SEC_KEY_STR_LEN + 1];
    char pending[DASH_SEC_KEY_STR_LEN + 1];
    int64_t currentSince; // 0 if confirmed while the clock wasn't set
};

KeyStoreData keystore;
bool keystoreLoaded = false;
SecKeyStore *store = nullptr;
int64_t rotationSeconds = 3 * 24 * 3600;

void zero(void *buf, size_t len) {
    dashSecZero(buf, len);
}

void emptyStore() {
    zero(&keystore, sizeof(keystore));
    keystore.version = KEYSTORE_VERSION;
}

bool generateKey(char out[DASH_SEC_KEY_STR_LEN + 1]) {
    uint8_t raw[KEY_RANDOM_BYTES];
    size_t olen = 0;
    bool ok = dashSecRandom(raw, sizeof(raw)) &&
              dashSecBase64Encode(out, DASH_SEC_KEY_STR_LEN + 1, &olen, raw, sizeof(raw)) &&
              (olen == DASH_SEC_KEY_STR_LEN);
    zero(raw, sizeof(raw));
    return ok;
}

} // namespace

void DashSecKeys::KeySet::wipe() {
    for (std::string *s : {&primary, &alts[0], &alts[1]}) {
        if (!s->empty()) {
            zero(&(*s)[0], s->size());
        }
        s->clear();
    }
    numAlts = 0;
}

void DashSecKeys::init(SecKeyStore *keyStore, int rotationDays) {
    DashSecLockGuard lock(DashSecLockId::keys);
    store = (keyStore != nullptr) ? keyStore : dashSecKeysDefaultStore();
    rotationSeconds = (int64_t)((rotationDays > 0) ? rotationDays : 1) * 24 * 3600;
    keystoreLoaded = false;
}

// Call with the keys lock held
void DashSecKeys::load() {
    if (keystoreLoaded) {
        return;
    }
    keystoreLoaded = true;
    if (store == nullptr) {
        store = dashSecKeysDefaultStore();
    }
    emptyStore();
    std::vector<uint8_t> blob;
    if ((store != nullptr) && store->load(blob)) {
        KeyStoreData loaded;
        if (blob.size() == sizeof(loaded)) {
            memcpy(&loaded, blob.data(), sizeof(loaded));
        }
        if ((blob.size() == sizeof(loaded)) && (loaded.version == KEYSTORE_VERSION)) {
            // Every string terminated, whatever was stored
            loaded.current[DASH_SEC_KEY_STR_LEN] = '\0';
            loaded.previous[DASH_SEC_KEY_STR_LEN] = '\0';
            loaded.pending[DASH_SEC_KEY_STR_LEN] = '\0';
            keystore = loaded;
        } else {
            ESP_LOGW(TAG_KEYS, "Discarding an S2 key store not understood (%u bytes)", (unsigned int)blob.size());
        }
        zero(&loaded, sizeof(loaded));
    }
    if (!blob.empty()) {
        zero(blob.data(), blob.size());
    }
}

// Call with the keys lock held
bool DashSecKeys::save() {
    std::vector<uint8_t> blob(sizeof(keystore));
    memcpy(blob.data(), &keystore, sizeof(keystore));
    bool ok = (store != nullptr) && store->save(blob);
    zero(blob.data(), blob.size());
    if (!ok) {
        ESP_LOGE(TAG_KEYS, "Can't save the S2 keys");
    }
    return ok;
}

bool DashSecKeys::s2Active() {
    DashSecLockGuard lock(DashSecLockId::keys);
    load();
    return keystore.current[0] != '\0';
}

bool DashSecKeys::get(KeySet &keys) {
    keys.wipe();
    DashSecLockGuard lock(DashSecLockId::keys);
    load();
    if (keystore.current[0] == '\0') {
        return false;
    }
    keys.primary = keystore.current;
    if (keystore.previous[0] != '\0') {
        keys.alts[keys.numAlts++] = keystore.previous;
    }
    // The server may already have the pending key, and the app have fetched it, before its echo reaches the device
    if (keystore.pending[0] != '\0') {
        keys.alts[keys.numAlts++] = keystore.pending;
    }
    return true;
}

std::string DashSecKeys::onServerLogin(const std::string &deviceID, time_t now) {
    DashSecLockGuard lock(DashSecLockId::keys);
    load();
    bool timeValid = (now >= MIN_VALID_TIME);

    if ((keystore.current[0] != '\0') && (keystore.currentSince == 0) && timeValid) {
        keystore.currentSince = now; // Confirmed before the clock was set: the interval starts now
        save();
    }

    if (keystore.pending[0] == '\0') {
        bool due = (keystore.current[0] == '\0') ||
                   (timeValid && (keystore.currentSince != 0) && ((int64_t)now - keystore.currentSince >= rotationSeconds));
        if (due) {
            if (generateKey(keystore.pending) && save()) {
                ESP_LOGI(TAG_KEYS, "New S2 key, waiting for the server to confirm it");
            } else {
                zero(keystore.pending, sizeof(keystore.pending)); // Never announce a key that wasn't saved
            }
        }
    }

    if (keystore.pending[0] == '\0') {
        return "";
    }
    std::string message = "\t";
    message += deviceID;
    message += "\tSEC\tKEY\t";
    message += keystore.pending;
    message += "\n";
    return message;
}

bool DashSecKeys::onServerKey(const std::string &key, time_t now) {
    DashSecLockGuard lock(DashSecLockId::keys);
    load();
    if ((keystore.pending[0] != '\0') && (key == keystore.pending)) {
        KeyStoreData before = keystore;
        strcpy(keystore.previous, keystore.current);
        strcpy(keystore.current, keystore.pending);
        zero(keystore.pending, sizeof(keystore.pending));
        keystore.currentSince = (now >= MIN_VALID_TIME) ? now : 0;
        bool saved = save();
        if (saved) {
            ESP_LOGI(TAG_KEYS, "S2 key confirmed by the server: now at S2");
        } else {
            keystore = before; // So it's announced again at the next login
        }
        zero(&before, sizeof(before));
        return saved;
    }
    if (key != keystore.current) {
        ESP_LOGW(TAG_KEYS, "SEC KEY from the server isn't the pending key: ignored");
    }
    return false;
}

bool DashSecKeys::clear() {
    DashSecLockGuard lock(DashSecLockId::keys);
    if (store == nullptr) {
        store = dashSecKeysDefaultStore();
    }
    emptyStore();
    keystoreLoaded = true;
    bool ok = (store != nullptr) && store->erase();
    ESP_LOGI(TAG_KEYS, "S2 keys forgotten: back to S1");
    return ok;
}

#endif // !ARDUINO || ARDUINO_ARCH_ESP32 || (ARDUINO_ARCH_RP2040 && DashioGeneric)
