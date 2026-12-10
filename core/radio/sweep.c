// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// Receiver sweeps (sweep.h)
#include <string.h>
#include "config.h"

#if CONFIG_SWEEP
#include "radio/sweep.h"
#include "radio/tones.h"

int8_t sweep_clamp(int16_t dbm)
{
	return (int8_t)(dbm < -127 ? -127 : dbm > 127 ? 127 : dbm);
}

bool sweep_level(sweep_t *s, uint32_t start_hz, uint32_t step_hz, uint8_t count, uint32_t now_ms)
{
	if (count > RADIO_SWEEP_MAX)
		count = RADIO_SWEEP_MAX;
	if (count == 0 || start_hz == 0)
		return false;
	if (s->kind == SWEEP_LEVEL && s->start_hz == start_hz && s->step_hz == step_hz && s->count == count) {
		s->kept_ms = now_ms;
		return true;
	}
	memset(s, 0, sizeof(*s));
	s->kind = SWEEP_LEVEL;
	s->start_hz = start_hz;
	s->step_hz = step_hz;
	s->count = count;
	memset(s->dbm, RADIO_SWEEP_NONE, sizeof(s->dbm));
	s->tuned_ms = s->kept_ms = s->last_ms = now_ms;
	return true;
}

bool sweep_tone(sweep_t *s, uint32_t hz, uint32_t now_ms)
{
#if CONFIG_SUBTONE
	if (hz == 0)
		return false;
	if (s->start_hz == hz && (s->kind == SWEEP_TONE || s->done)) {
		s->kept_ms = now_ms;
		return s->kind == SWEEP_TONE;	// a finished search stays finished
	}
	memset(s, 0, sizeof(*s));
	memset(s->dbm, RADIO_SWEEP_NONE, sizeof(s->dbm));
	s->kind = SWEEP_TONE;
	s->start_hz = hz;
	s->tuned_ms = s->kept_ms = s->last_ms = now_ms;
	return true;
#else
	(void)s;
	(void)hz;
	(void)now_ms;
	return false;
#endif
}

void sweep_end(sweep_t *s)
{
	s->kind = SWEEP_OFF;	// the readings and the tone found stay for the view
	s->carrier = false;
}

uint32_t sweep_hz(const sweep_t *s)
{
	return s->kind == SWEEP_LEVEL ? s->start_hz + s->step_hz * s->at : s->start_hz;
}

uint16_t sweep_tone_dhz(const sweep_t *s)
{
#if CONFIG_SUBTONE
	return s->kind == SWEEP_TONE && s->at < TONES_CTCSS_COUNT ? tones_ctcss[s->at] : 0;
#else
	(void)s;
	return 0;
#endif
}

#if CONFIG_SUBTONE
static sweep_act_t tone_poll(sweep_t *s, uint32_t now_ms, bool carrier, bool tone_ok)
{
	uint32_t dt = now_ms - s->last_ms;
	if (dt > 100u)
		dt = 100u;	// a late poll doesn't count as a long carrier
	s->carrier = carrier;
	if (!carrier) {
		s->matches = 0;
		return SWEEP_STAY;	// nothing to judge: the tone stays until someone talks
	}
	if (tone_ok) {
		if (++s->matches >= SWEEP_TONE_MATCHES) {
			s->found_dhz = tones_ctcss[s->at];
			s->done = true;
			return SWEEP_END;
		}
		return SWEEP_STAY;
	}
	s->matches = 0;
	s->carrier_ms += dt;
	if (s->carrier_ms < SWEEP_TONE_CARRIER_MS)
		return SWEEP_STAY;
	if (++s->at >= TONES_CTCSS_COUNT) {
		s->done = true;		// a carrier without any of the tones
		s->found_dhz = 0;
		return SWEEP_END;
	}
	s->carrier_ms = 0;
	s->tuned_ms = now_ms;
	return SWEEP_RETUNE;
}
#endif

sweep_act_t sweep_poll(sweep_t *s, uint32_t now_ms, int16_t dbm, bool carrier, bool tone_ok)
{
	if (s->kind == SWEEP_OFF)
		return SWEEP_END;
	if (now_ms - s->kept_ms >= SWEEP_KEEP_MS)
		return SWEEP_END;
	sweep_act_t act = SWEEP_STAY;
	if (now_ms - s->tuned_ms >= SWEEP_SETTLE_MS) {
		if (s->kind == SWEEP_LEVEL) {
			s->dbm[s->at] = sweep_clamp(dbm);
			if (++s->at >= s->count) {
				s->at = 0;
				s->passes++;
			}
			s->tuned_ms = now_ms;
			act = SWEEP_RETUNE;
		}
#if CONFIG_SUBTONE
		else {
			act = tone_poll(s, now_ms, carrier, tone_ok);
		}
#endif
	}
	(void)carrier;
	(void)tone_ok;
	s->last_ms = now_ms;
	return act;
}

void sweep_view(const sweep_t *s, radio_sweep_view_t *v)
{
	v->state = s->kind == SWEEP_LEVEL ? RSWEEP_LEVEL : s->kind == SWEEP_TONE ? RSWEEP_TONE :
		   v->state == RSWEEP_REFUSED ? RSWEEP_REFUSED : RSWEEP_OFF;
	bool tone = s->kind == SWEEP_TONE || s->done;
	if (!tone) {
		v->start_hz = s->start_hz;
		v->step_hz = s->step_hz;
		v->count = s->count;
		v->passes = s->passes;
		memcpy(v->dbm, s->dbm, sizeof(v->dbm));
	}
	v->tone_hz = tone ? s->start_hz : 0;
	v->tones_tried = tone ? s->at : 0;
	v->carrier = s->kind == SWEEP_TONE && s->carrier;
	v->tone_done = s->done;
	v->tone_dhz = s->found_dhz;
}

#endif
