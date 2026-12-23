// Horloge en millisecondes fournie par la plateforme (millis() sur la carte, temps simulé sur PC).
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
uint32_t cupola_tick_ms(void);
#ifdef __cplusplus
}
#endif
