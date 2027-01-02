/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ReSkate 5 (RESKATE_LEAN): PC5's Windows programs in processes of their own (pc5_children.h) are left out. They could never start:
 * PW_PC5_CHILDREN is always 0 for ReSkate (pc5_reskate_begin.h), and env.txt may not set that name (pc5_game_env_name_ok), so
 * pc5_children_init was never reached. Right-to-left text, languages and the loading screen stay PC5's. */
#ifdef RESKATE_LEAN
#include "pc5_children.h"
#include <errno.h>

int pc5_children_init(const Pc5ChildrenConfig *config) { (void)config; return -1; }
int pc5_children_spawn(const char *const *argv, const char *const *envp, int server_fd)
{
    (void)argv, (void)envp, (void)server_fd;
    errno = ENOSYS;
    return -1;
}
int pc5_children_signal(pid_t pid, long tid, int signal)
{
    (void)pid, (void)tid, (void)signal;
    errno = ESRCH;
    return -1;
}
void pc5_children_stop(const char *reason) { (void)reason; }
unsigned pc5_children_running(void) { return 0; }
#endif
