// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// Scenes of the color themes and of our functions on the side keys (tools/apreslebip_check.py, ab_scene_base.c)
#include "ab_set.h"
#include "ab_theme.h"

void abs_home(void);

// SIM home_sun {"th": 1}
void abs_home_sun(void)
{
	ab_theme_use(1);
	abs_home();
	ab_theme_use(0);
}

// SIM home_night {"th": 2}
void abs_home_night(void)
{
	ab_theme_use(2);
	abs_home();
	ab_theme_use(0);
}

// SIM home_old {"th": 3}
void abs_home_old(void)
{
	ab_theme_use(3);
	abs_home();
	ab_theme_use(0);
}

// SIM touches_noter {"v": "touches", "sel": 6, "kf": {"sk1": 6, "sk2": 2}}
void abs_touches_noter(void)
{
	ab_touches_t m = { .key = 0, .sel = 6, .cur = 6 };
	ab_touches_draw(&m);
}
