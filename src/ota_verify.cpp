#include "ota_verify.h"

#include <cstring>

#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>

bool otaSignatureValid(const char* publicKeyPem, const char* message, const uint8_t* signature, size_t signatureLength) {
  if (!publicKeyPem || !publicKeyPem[0]) return false;
  uint8_t hash[32];
  if (mbedtls_sha256_ret(reinterpret_cast<const uint8_t*>(message), strlen(message), hash, 0) != 0) return false;
  mbedtls_pk_context key;
  mbedtls_pk_init(&key);
  // Pour du PEM, mbedTLS veut la longueur avec le zéro final.
  bool ok = mbedtls_pk_parse_public_key(&key, reinterpret_cast<const uint8_t*>(publicKeyPem), strlen(publicKeyPem) + 1) == 0;
  ok = ok && mbedtls_pk_can_do(&key, MBEDTLS_PK_ECDSA);
  ok = ok && mbedtls_pk_verify(&key, MBEDTLS_MD_SHA256, hash, sizeof hash, signature, signatureLength) == 0;
  mbedtls_pk_free(&key);
  return ok;
}
