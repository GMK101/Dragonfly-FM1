#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "DRAGONFLY"
#define APP_TAGLINE "by GMK"
/* The standard boot screen has a pale background. */
#define APP_SPLASH_RGB RGB(24, 68, 61)
#define APP_BLOCK 256u

/* The platform owns panel calibration. Dragonfly keeps its controls in RAM. */
enum { OBJ_PANEL, OBJ_NOBJ };
#define APP_STORE_MAP {0xDC000u}

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
