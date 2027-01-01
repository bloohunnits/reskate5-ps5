/* The line of finished frames before the TV, worked out from times alone (no Windows calls, so test/unit/line_test.c runs this very code).
 * The TV takes one frame every 16.6834 ms. ln_done() follows the line from the moment each frame is finished; ln_next() says when the next Present may return.
 * v1 kept the game a little slower than the TV for good: the line emptied over 20 s, the TV repeated a picture, and again (measured on the PS5, 2026-12-31).
 * v2 fills the line to `spare` ms and then keeps exactly the TV's speed. */
#define LN_TV 16.6834
typedef struct { double spare, shown, wait, lag, low, low2, since, next, last, gap; long repeats; int started; } LINE;
static void ln_done(LINE *l, double sent, double t) {   /* a frame handed over at `sent` was finished at t (ms) */
    double turn = l->shown + LN_TV;
    if (!l->started || t - l->shown > 500) { l->started = 1; l->shown = t + LN_TV / 2; l->wait = LN_TV / 2; l->lag = l->low = l->low2 = t - sent; l->since = t; return; }
    if (turn < t) { double n = 1; while (turn + n * LN_TV < t) n++; l->repeats += (long)n; turn += n * LN_TV; }  /* missed its turn */
    l->shown = turn; l->wait += (turn - t - l->wait) * .02;
    /* With every picture taken, frames wait to be finished instead: that shows as more time from handed over to finished than the lowest of the last 15 to 30 s. */
    l->lag += (t - sent - l->lag) * .05; if (l->lag < l->low) l->low = l->lag;
    if (t - l->since > 15000) { l->since = t; l->low2 = l->low; l->low = l->lag; }
}
static double ln_next(LINE *l, double t) {          /* Present came back at t: how long to wait, 0 = not at all */
    if (l->last && t - l->last < 100) l->gap += (t - l->last - l->gap) * .05;
    l->last = t; if (l->gap < 15.5) { l->next = 0; return 0; }              /* the game aims above 60 */
    double base = l->low < l->low2 ? l->low : l->low2, extra = l->lag - base > 1.5 ? l->lag - base - 1.5 : 0;
    double over = l->wait + extra - l->spare, step = LN_TV + (over > 8 ? .16 : over < -8 ? -.1 : over * .01);  /* a short line: the game fills it at its own speed */
    if (!l->next || t > l->next + step) { l->next = t + step; return 0; }   /* one late frame is caught up, more start afresh */
    double left = l->next - t; l->next += step; return left > 0 ? left : 0;
}
