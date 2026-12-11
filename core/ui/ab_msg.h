// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The Texte app's screens and the discreet mode (ab_msg.c draws them from these models; ab_texte_screen.c,
// ab_relire_screen.c, ab_ecrire_screen.c, ab_msgs_screen.c and ab_discret_screen.c run them on the radio)
#pragma once
#include "ab_ds.h"
#include "ab_store.h"

#define AB_MSG_LEN	140	// a message's characters in DMR (the UX's 140)
#define AB_MSG_FM_LEN	60	// in FM (the simulator's 60; FM text has no modem yet: a send there is refused)
#define AB_QUICK_N	AB_QUICK_MAX	// the quick messages (ab_store.h, AB_QUICK_LEN characters each)
#define AB_MSGS_ROWS	4	// the history's rows on screen

// .dest: "Pour [A] Golf" (both cards: "Pour [A][B] Golf + HAUTE") and, against the right edge, ◎ (the knob changes
// it) or the count "11 / 140"
typedef struct {
	char card;			// 'A', 'B', or 'X': both (A et B)
	char name[AB_TEXT_MAX];
	char count[12];			// "" draws ◎
} ab_dest_t;

typedef struct {
	ab_dest_t d;
	uint8_t sel;			// 0..3 a quick message, 4 "Ecrire un message ›" (framed blue / amber / both as card)
	char quick[AB_QUICK_N][AB_QUICK_LEN + 1];
} ab_texte_t;

typedef struct {
	ab_dest_t d;
	char text[AB_MSG_LEN * 2 + 1];	// UTF-8
	char send_key[8];		// the key that sends: "PTT" in the simulator
} ab_relire_t;

typedef struct {
	ab_dest_t d;
	char text[AB_MSG_LEN * 2 + 1];
	char del_key[8];		// the key that erases: "*" in the simulator
} ab_ecrire_t;

typedef struct {
	bool in;			// received (a bubble on the left), else sent (on the right)
	char card;			// the card it came in on or went out from ('A', 'B'), 0 = none shown
	char name[AB_TEXT_MAX];
	char age[20];			// "2 min", "Remis" (a message to one player, delivered: no age)
	char text[AB_MSG_LEN * 2 + 1];
} ab_msg_row_t;

typedef struct {
	uint8_t n, sel;			// the rows shown, the selected one among them
	ab_msg_row_t row[AB_MSGS_ROWS];
	char del_key[8];
} ab_msgs_t;

// A line of the discreet screen: words, a card's letter (0: none), words
typedef struct {
	char pre[AB_TEXT_MAX];
	char card;
	char post[AB_TEXT_MAX];
} ab_disc_line_t;

typedef struct {
	ab_disc_line_t ptt;		// "PTT sur [A] GOLF"
	ab_disc_line_t watch;		// "Ecoute aussi [B] HAUTE", "Scan en cours : ...", "[A] seul"
	bool pos;			// the position goes on being sent to the command post
} ab_discret_t;

void ab_texte_draw(const ab_texte_t *m);
void ab_relire_draw(const ab_relire_t *m);
void ab_ecrire_draw(const ab_ecrire_t *m);
void ab_msgs_draw(const ab_msgs_t *m);
void ab_discret_draw(const ab_discret_t *m);

// Shared by the screens on the radio (ab_texte_screen.c): where the message goes and what it says. A card's own
// destination (A, B, both) or one of A's others (a talkgroup of its RX group list, a player)
typedef struct {
	char card;			// 'A', 'B', 'X' (both: A's target and B's)
	uint32_t id;			// talkgroup or DMR ID, 0: none (an FM channel)
	bool group;
	uint32_t id_b;			// X: B's
	bool group_b;
	char name[AB_TEXT_MAX];
} ab_msg_dest_t;
extern ab_msg_dest_t ab_msg_to;
extern char ab_msg_text[AB_MSG_LEN * 2 + 1];
extern int8_t ab_msg_quick_edit;	// ecrire edits this quick message (16 characters), -1: a message
void ab_msg_dest_line(ab_dest_t *d, bool count, const char *text);
// Texte opens next with this destination (a player's Fiche: Message), else with the talk target
void ab_msg_dest_preset(uint32_t id, bool group, const char *name);
// The row Texte is on (0..3 a quick message, 4 "Ecrire un message"): Relire's Back sets 0, Messages' 4 (the simulator's
// go('texte', n))
void ab_texte_select(uint8_t row);
// Texte sets it before opening Messages, which reads it once: its Back goes to Texte then (else Home)
extern bool ab_msgs_from_texte;
// The characters ab_msg_to takes: AB_MSG_LEN, AB_MSG_FM_LEN when it goes on an FM channel
unsigned ab_msg_max(void);
// The messages sent from here, newest first (the radio's inbox holds only those received)
#define AB_SENT_MAX	8
typedef struct {
	uint32_t ms;
	char card;			// the card it went out from, 0 both
	char name[AB_TEXT_MAX];
	char text[AB_MSG_LEN * 2 + 1];
	bool to_one;			// to one player: its delivery is watched
	bool delivered;			// ... and confirmed ("Remis")
} ab_sent_t;
uint8_t ab_msg_sent_count(void);
const ab_sent_t *ab_msg_sent(uint8_t i);
// Every view (ab_view_tick): a message just received takes the card it came in on (B when dual watch heard it on B)
void ab_msg_cards_tick(void);
void ab_msg_sent_delete(uint8_t i);
void ab_msg_sent_clear(void);
bool ab_msg_send(void);		// sends ab_msg_text to ab_msg_to; a toast either way; true: sent
// Every view (ab_view_tick): the send going on (one card after the other, PTT taken to the other card and back) and
// the delivery of the last message to one player
void ab_msg_tick(uint32_t now_ms);
// A send has PTT on the other card for now (an "A et B" leg): the position waits (ab_pos.h)
bool ab_msg_borrowing(void);
// The data service's last text message result after serial: AB_SMS_* (weak: the host tests give theirs); *serial the
// event's
enum { AB_SMS_NONE, AB_SMS_DELIVERED, AB_SMS_SENT, AB_SMS_FAILED };
uint8_t ab_sms_result(uint32_t *serial);
// Discreet mode: leave it (light and key beeps back). Back held goes Home without the screen seeing the key: Home
// should call this
void ab_discret_leave(void);
// PTT on Relire and Partage (confirm) sends instead of keying the radio: while one of them is on top (keys not
// locked), the input layer keeps PTT from the radio (ui_svc_ptt_block) and the screen gets ACT_PTT. Called with every
// view and when those screens come and go: it takes PTT or gives back what the key lock wants
void ab_ptt_sync(void);
