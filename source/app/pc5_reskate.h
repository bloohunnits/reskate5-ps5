/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ReSkate 5: readies an uploaded game folder before each start, so a player only copies
 * their own ReSkate folder to the console and starts the app. Used by pc5_tile.c, and only
 * in an app that carries pc5/reskate/ (PC5 itself doesn't). */
#ifndef PC5_RESKATE_H
#define PC5_RESKATE_H

#include "pc5.h"

#define PC5_RESKATE_ID "reskate"

typedef struct Pc5ReskatePrep {
    char root[PC5_PATH], app[PC5_PATH], prefix[PC5_PATH], game[PC5_PATH];
    int stage;
    Pc5Buf list;                 /* the Windows template's paths, NUL between them */
    size_t at;
    int pass;                    /* 0 files and folders, 1 the registry, 2 system.reg */
    unsigned copied;             /* template files copied by this start */
    unsigned changed;            /* files this start put in place or changed */
    char error[PC5_ERROR];
} Pc5ReskatePrep;

/* 1 when app is ReSkate 5 and id its game. */
int pc5_reskate_app(const char *app, const char *id);
void pc5_reskate_begin(Pc5ReskatePrep *prep, const char *root, const char *app);
/* Works for about budget_ms: 1 ready, 0 more to do, -1 it can't start (prep->error). */
int pc5_reskate_step(Pc5ReskatePrep *prep, int budget_ms);
void pc5_reskate_end(Pc5ReskatePrep *prep);
/* 0 when the player's reskate-loader.txt turns the start picture off (RESKATE_LOADER_COVER=0). */
int pc5_reskate_cover(const char *root);
/* Why the last start of this process couldn't go on, or "". */
const char *pc5_reskate_problem(void);
/* The same for a later step's reason, when there is none yet. */
void pc5_reskate_note(const char *text);
/* This process was started as ReSkate 5: a message's end closes the app, not opens PC5's library. */
int pc5_reskate_active(void);
/* The player closed the message; and whether they have (pc5_console.c then ends the app). */
void pc5_reskate_leave(void);
int pc5_reskate_left(void);

#endif
