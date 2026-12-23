/*
 * Ported from esp-idf-dashio: sec/include/dashio_sec_lock.hpp @ 28980a1
 * Changes: none (moved beside the .cpp files).
 * Carry esp-idf-dashio changes across with DashioESP's extras/check_upstream.sh.
 */
/*
 * dashio_sec_lock.hpp
 *
 * The locks for sec/'s shared state (every session's keys and counters, S2's key store) and the crypto's random
 * generator, as plain functions, so sec/ needs no threading library: a platform whose C++ library has no mutex (an
 * Arduino board's core, for one) supplies these with its own. This library's version is in sec_crypto_mbedtls.cpp,
 * beside the crypto; where the C++ library has no mutex (or with DASH_SEC_LOCKS_EXTERNAL defined) that file leaves
 * them out, and the platform supplies them, all three, for that file's crypto too.
 */

#ifndef DASHIO_SEC_LOCK_HPP
#define DASHIO_SEC_LOCK_HPP

enum class DashSecLockId {
    session, // Every session's: as zephyr-dashio's one lock
    keys,    // S2's key store
    rng,     // The crypto's random generator: taken inside the other two (making a key), so a lock of its own
};

// Not recursive: a holder never takes the same lock again
void dashSecLock(DashSecLockId id);
void dashSecUnlock(DashSecLockId id);

// Holds a lock for its scope
class DashSecLockGuard {
public:
    explicit DashSecLockGuard(DashSecLockId id) : lockId(id) { dashSecLock(lockId); }
    ~DashSecLockGuard() { dashSecUnlock(lockId); }
    DashSecLockGuard(const DashSecLockGuard &) = delete;
    DashSecLockGuard &operator=(const DashSecLockGuard &) = delete;

private:
    DashSecLockId lockId;
};

#endif
