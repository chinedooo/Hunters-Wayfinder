/* Stands in for OpenSSL: the one function the map uses, through Windows' own SHA-256. */
#include <windows.h>
#include <bcrypt.h>
unsigned char *SHA256(const unsigned char *data, size_t n, unsigned char *out) {
    static unsigned char shared[32];
    BCRYPT_ALG_HANDLE a = 0; BCRYPT_HASH_HANDLE h = 0; unsigned char *result = 0;
    if (!out) out = shared;
    if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, 0, 0) < 0) return 0;
    if (BCryptCreateHash(a, &h, 0, 0, 0, 0, 0) >= 0) {
        int ok = 1;
        while (n && ok) { ULONG k = n > 0x10000000 ? 0x10000000 : (ULONG)n; ok = BCryptHashData(h, (PUCHAR)data, k, 0) >= 0; data += k; n -= k; }
        if (ok && BCryptFinishHash(h, out, 32, 0) >= 0) result = out;
        BCryptDestroyHash(h);
    }
    BCryptCloseAlgorithmProvider(a, 0);
    return result;
}
