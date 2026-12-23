// Configuration LVGL commune au firmware et au simulateur.
// Tout ce qui n'est pas défini ici garde la valeur par défaut de LVGL 8.3.
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_DEPTH 16
#define LV_MEM_CUSTOM 1

#define LV_TICK_CUSTOM 1
#define LV_TICK_CUSTOM_INCLUDE "cupola_tick.h"
#define LV_TICK_CUSTOM_SYS_TIME_EXPR (cupola_tick_ms())

#define LV_USE_LOG 0
#define LV_USE_QRCODE 1

#endif
