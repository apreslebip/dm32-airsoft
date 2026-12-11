// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The Cursor on Target event of the position to the command post (ab_cot.h)
#include <stdio.h>
#include <string.h>
#include "ab_cot.h"

// Days since 1970-01-01 of a civil date, and back (the proleptic Gregorian calendar)
static int32_t days_from_civil(int32_t y, uint32_t m, uint32_t d)
{
	y -= m <= 2;
	int32_t era = (y >= 0 ? y : y - 399) / 400;
	uint32_t yoe = (uint32_t)(y - era * 400);
	uint32_t doy = (153 * (m + (m > 2 ? (uint32_t)-3 : 9)) + 2) / 5 + d - 1;
	uint32_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
	return era * 146097 + (int32_t)doe - 719468;
}

static void civil_from_days(int32_t z, int32_t *y, uint32_t *m, uint32_t *d)
{
	z += 719468;
	int32_t era = (z >= 0 ? z : z - 146096) / 146097;
	uint32_t doe = (uint32_t)(z - era * 146097);
	uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	uint32_t mp = (5 * doy + 2) / 153;
	*d = doy - (153 * mp + 2) / 5 + 1;
	*m = mp < 10 ? mp + 3 : mp - 9;
	*y = (int32_t)yoe + era * 400 + (*m <= 2);
}

// "2026-12-10T13:32:00Z", s seconds after the date and time
static void stamp(char out[40], int32_t days, uint32_t sod, uint32_t s)
{
	sod += s;
	days += (int32_t)(sod / 86400u);
	sod %= 86400u;
	int32_t y;
	uint32_t m, d;
	civil_from_days(days, &y, &m, &d);
	snprintf(out, 40, "%04ld-%02lu-%02luT%02lu:%02lu:%02luZ", (long)y, (unsigned long)m, (unsigned long)d,
		 (unsigned long)(sod / 3600u), (unsigned long)(sod / 60u % 60u), (unsigned long)(sod % 60u));
}

// 1e-7 degree as "-12.3456789"
static void deg(char out[16], int32_t v)
{
	uint32_t a = v < 0 ? (uint32_t)-(int64_t)v : (uint32_t)v;
	snprintf(out, 16, "%s%lu.%07lu", v < 0 ? "-" : "", (unsigned long)(a / 10000000u), (unsigned long)(a % 10000000u));
}

size_t ab_cot_build(char *out, size_t n, const ab_cot_t *c)
{
	uint32_t dd = c->date / 10000u, mm = c->date / 100u % 100u, yy = c->date % 100u;
	uint32_t h = c->hms / 10000u, mi = c->hms / 100u % 100u, se = c->hms % 100u;
	if (n == 0 || dd < 1 || dd > 31 || mm < 1 || mm > 12 || h > 23 || mi > 59 || se > 60)
		return 0;
	int32_t days = days_from_civil(2000 + (int32_t)yy, mm, dd);
	uint32_t sod = h * 3600u + mi * 60u + (se > 59 ? 59 : se);
	char t[40], st[40], la[16], lo[16], cs[24];
	stamp(t, days, sod, 0);
	stamp(st, days, sod, AB_COT_STALE_S);
	deg(la, c->lat);
	deg(lo, c->lon);
	if (c->callsign != NULL && c->callsign[0])
		snprintf(cs, sizeof cs, "%s", c->callsign);
	else
		snprintf(cs, sizeof cs, "ID %lu", (unsigned long)c->id);
	// the callsign is the radio's name from the codeplug: no XML special characters in it
	for (char *p = cs; *p; p++)
		if (*p == '<' || *p == '>' || *p == '&' || *p == '"' || *p == '\'')
			*p = '_';
	int k = snprintf(out, n,
			 "<event version=\"2.0\" uid=\"FieldDM-%lu\" type=\"a-f-G-U-C\" how=\"m-g\" time=\"%s\" start=\"%s\" "
			 "stale=\"%s\"><point lat=\"%s\" lon=\"%s\" hae=\"9999999.0\" ce=\"%lu\" le=\"9999999.0\"/><detail>"
			 "<contact callsign=\"%s\"/><__group name=\"Cyan\" role=\"%s\"/></detail></event>",
			 (unsigned long)c->id, t, t, st, la, lo, (unsigned long)c->err_m, cs, c->role);
	return k > 0 && (size_t)k < n ? (size_t)k : 0;
}

// The first place of the text t (NUL-terminated) in the n bytes at s, NULL none
static const uint8_t *find(const uint8_t *s, size_t n, const char *t)
{
	size_t k = strlen(t);
	for (size_t i = 0; k <= n && i <= n - k; i++)
		if (memcmp(s + i, t, k) == 0)
			return s + i;
	return NULL;
}

bool ab_cot_role(const uint8_t *ev, size_t n, char *role, size_t cap)
{
	if (cap == 0 || find(ev, n, "<event ") != ev || find(ev, n, "uid=\"FieldDM-") == NULL)
		return false;
	const char *key = "<__group ";
	const uint8_t *g = find(ev, n, key);
	if (g == NULL)
		return false;
	size_t rest = n - (size_t)(g - ev);
	const uint8_t *r = find(g, rest, " role=\"");
	if (r == NULL)
		return false;
	r += 7;
	size_t k = 0;
	while (r + k < ev + n && r[k] != '"' && r[k] != '/' && r[k] != '>')
		k++;
	if (r + k >= ev + n || r[k] != '"' || k == 0)
		return false;
	if (k >= cap)
		k = cap - 1;
	memcpy(role, r, k);
	role[k] = '\0';
	return true;
}
