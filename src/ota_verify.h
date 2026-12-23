// Vérifie la signature ECDSA P-256 d'un manifeste de mise à jour.
#pragma once
#include <cstddef>
#include <cstdint>

// `message` est le texte signé ; `signature` est au format DER.
// Renvoie false si la signature est fausse ou si `publicKeyPem` est vide ou illisible.
bool otaSignatureValid(const char* publicKeyPem, const char* message, const uint8_t* signature, size_t signatureLength);
