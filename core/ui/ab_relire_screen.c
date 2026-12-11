// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Relire on the radio: the message and where it goes, before it leaves. PTT sends it, as the simulator: while this
// screen (or Partage's confirm) is on top, the input layer keeps PTT from the radio (ab_ptt_sync) and ui_app.c hands
// it to the screen (ab_ptt_wanted). Back cancels to Texte. Also the PTT hooks of ab_hooks.h
#include <string.h>
#include "ab_hooks.h"
#include "ab_msg.h"
#include "ab_team.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

// One of the screens that send on PTT is on top, the keys free
static bool ptt_screen(void)
{
	uint8_t scr = ui_frame()->scr;
	if ((scr == SCR_AB_EQUIPE || scr == SCR_AB_FICHE) && !ui_st.locked)
		return ab_equipe_nopos();	// a player without a position: PTT says so and sends nothing
	return (scr == SCR_AB_RELIRE || scr == SCR_AB_PARTAGE3) && !ui_st.locked;
}

static bool ptt_held;	// we keep PTT from the radio

void ab_ptt_sync(void)
{
	bool want = ptt_screen();
	// taken, or given back to what the key lock wants (set_locked in ui_app.c); left alone otherwise
	if (want || ptt_held)
		ui_svc_ptt_block(want || (ui_st.locked && !ui_st.ptt_locked));
	ptt_held = want;
}

bool ab_ptt_wanted(void)
{
	return ptt_held && ptt_screen();
}

void ab_home_reached(void)
{
	ab_ptt_sync();
}

static void draw(void)
{
	static ab_relire_t m;
	memset(&m, 0, sizeof m);
	ab_msg_dest_line(&m.d, true, ab_msg_text);
	strcpy(m.text, ab_msg_text);
	strcpy(m.send_key, "PTT");
	ab_relire_draw(&m);
}

static void enter(void)
{
	ab_ptt_sync();
}

static bool key(const input_event_t *ev)
{
	switch (ev->action) {
	case ACT_PTT:
		if (ev->gesture == GESTURE_DOWN)
			(void)ab_msg_send();	// Home when it went: PTT goes back to the radio there
		return true;
	case ACT_BACK:
		if (ev->gesture == GESTURE_PRESS) {
			ui_pop();
			ab_texte_select(0);	// the simulator's go('texte'): the first row
			ab_ptt_sync();
			ui_toast("Message annulé");
		}
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_relire_screen = {
	.name = "ab-relire", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
