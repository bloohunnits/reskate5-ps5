/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ReSkate 5's own pc5_game_begin (RESKATE_LEAN), part of pc5_game.c: Windows' files and settings made ready, then what the game's
 * Wine, graphics and sound read from the environment. Left out of PC5's: what it does for other games (Steam, GOG, Godot,
 * Infinity Engine, Java launchers), programs of its own choosing, and the messages it sends its maker's server while a game runs. */
static void rs5_env(const char *name, const char *value) { if (value) setenv(name, value, 1); else unsetenv(name); }

static void rs5_windows(Pc5GameSession *game, const char *root, const char *prefix, const char *app)
{
    long processors = sysconf(_SC_NPROCESSORS_ONLN);
    const struct { const char *what; int done; } steps[] = {
        { "media", pc5_prefix_media(root, prefix, app) },       { "system files", pc5_prefix_system(root, prefix, app) },
        { "DXVK", pc5_prefix_dxvk(root, prefix, app) },         { ".NET settings", pc5_prefix_dotnet(root, prefix, app) },
        { "fonts", pc5_prefix_fonts(root, prefix, app) },
        { "Arial", pc5_prefix_arial(root, prefix, app) },       { "versions", pc5_prefix_versions(root, prefix) },
        { "runtimes", pc5_prefix_runtimes(root, prefix) },
        { "processors", pc5_prefix_hardware(root, prefix, "", processors > 0 ? (int)processors : 8) },
        { "DirectX 9 files", pc5_prefix_dx9(root, prefix) },   /* Microsoft's own, where the player put them in pc5/dx9 */
    };
    for (size_t i = 0; i < sizeof(steps) / sizeof(steps[0]); i++)
        if (steps[i].done) say(game, "ReSkate 5 Windows %s %s", steps[i].what, steps[i].done > 0 ? "put in place" : "failed");
}

void pc5_game_begin(Pc5GameSession *game, const Pc5GameOps *ops, const char *root, const char *app, const char *prefix,
                    const char *title)
{
    Pc5Controls c;
    char text[64], names[512];
    int wide, accepted = 0, fast = 0, set;

    memset(game, 0, sizeof(*game));
    game->ops = *ops;
    if (!root) root = "";
    if (!prefix) prefix = "";
    pc5_settings_load(root, &game->settings);
    pc5_copy(game->app, sizeof(game->app), app ? app : "");
    pc5_copy(game->title, sizeof(game->title), title ? title : "");
    pc5_copy(game->root, sizeof(game->root), root);
    pc5_copy(game->prefix, sizeof(game->prefix), prefix);
    game->cover_tint = cover_tint(root, prefix);
    game->light_target = bright(game->cover_tint);
    game->resistance = game->settings.triggers == PC5_TRIGGERS_RESISTANCE || game->settings.triggers == PC5_TRIGGERS_BOTH;
    if (root[0]) pc5_kmsg_start(root, ops->log);
    if (prefix[0] && app && app[0]) rs5_windows(game, root, prefix, app);

    pc5_controls_load(root, prefix, &c);
    game->frame_generation = c.frame_generation;
    game->fps_cap = c.fps_cap;
    game->create_kept = c.create_kept && c.mode != PC5_PAD_KEYBOARD;
    game->two_finger_key = c.mode == PC5_PAD_KEYBOARD && strcmp(pc5_keys[c.key[PC5_TWO_FINGER] % pc5_key_count].name, "none");

    /* Input and language. */
    rs5_env("WINE_PS5_CURSOR_IDLE_MS", c.pointer_hide ? "5000" : "0");
    rs5_env("WINE_PS5_KEYBOARD", game->settings.keyboard_us ? "us"
            : pc5_keyboard_layout(game->settings.language, ops->console_language ? ops->console_language() : -1));
    {
        const char *locale = game->settings.language[0] ? pc5_language_locale(game->settings.language) : NULL;
        rs5_env("PW_PC5_LOCALE", locale ? locale : "");
    }
    /* Graphics memory the game is told of; the console's is shared with everything else. */
    snprintf(text, sizeof(text), "dxgi.maxDeviceMemory = %d",
             c.video_memory_mb >= 512 && c.video_memory_mb <= 6144 ? c.video_memory_mb : 4096);
    rs5_env("DXVK_CONFIG", c.video_memory_full ? NULL : text);
    /* The picture: an ultrawide output when the TV takes it, 120 Hz, frame generation or a frame cap, and its shape. */
    wide = c.resolution == 4 ? 2560 : c.resolution == 3 ? 3440 : 0;
    if (wide && ops->hdmi_ultrawide) {
        int high = wide == 2560 ? 1080 : 1440;
        if (game->settings.high_refresh) accepted = fast = ops->hdmi_ultrawide(wide, high, 1) == 0;
        if (!accepted) accepted = ops->hdmi_ultrawide(wide, high, 0) == 0;
        say(game, "ReSkate 5 ultrawide output %dx%d %s%s", wide, high, accepted ? "accepted" : "refused", fast ? " at 120 Hz" : "");
    }
    rs5_env("PW_PC5_HDMI_UW", !accepted ? NULL : wide == 2560 ? "2560x1080" : "3440x1440");
    fast = game->settings.high_refresh && (!accepted || fast);
    rs5_env("PW_PC5_HIGH_REFRESH", fast ? "1" : "0");
    const int generator = game->frame_generation == 2 && !fast ? 1 : game->frame_generation;
    rs5_env("PW_PC5_FRAMEGEN", generator == 1 ? "1" : NULL);
    rs5_env("PW_FRAMEGEN", generator == 2 ? "3" : NULL);
    snprintf(text, sizeof(text), "%d", game->fps_cap);
    rs5_env("PW_PC5_FPS_CAP", !generator && (game->fps_cap == 30 || game->fps_cap == 40 || game->fps_cap == 60) ? text : NULL);
    rs5_env("PW_PC5_STRETCH", c.stretch ? "1" : NULL);
    {   /* Skate.exe, or the program it asked for */
        char program[PC5_PATH] = "";
        const char *name = prefix[0] && !pc5_game_program(root, prefix, program, sizeof(program)) ? program + strlen(program) : program;
        while (name > program && name[-1] != '/' && name[-1] != '\\') name--;
        rs5_env("MESA_PROCESS_NAME", name[0] ? name : NULL);
    }
    setenv("MESA_DISK_CACHE_DATABASE_NUM_PARTS", "4", 0);   /* fewer open files: the console allows about 250 */
    /* Wine: no second program beside the game; one it asks for as it closes is noted in this file (pc5_handoff_take). */
    rs5_env("PW_PC5_CHILDREN", "0");
    {
        char file[PC5_PATH], dir[PC5_PATH];
        int noted = prefix[0] && !pc5_handoff_env(root, prefix, file, sizeof(file), dir, sizeof(dir));
        if (noted) unlink(file);
        rs5_env("PW_HANDOFF", noted ? file : NULL);
        rs5_env("PW_HANDOFF_DIR", noted ? dir : NULL);
    }
    {   /* A program the game asked for is told who started it, as PC5 does. */
        static Pc5HandoffParent parent;
        int known = prefix[0] && pc5_handoff_parent(root, prefix, &parent);
        rs5_env("PW_HANDOFF_PARENT", known ? parent.name : NULL);
        rs5_env("PW_HANDOFF_PARENT_PATH", known && parent.path[0] ? parent.path : NULL);
        rs5_env("PW_HANDOFF_PARENT_COMMAND", known && parent.command[0] ? parent.command : NULL);
        rs5_env("PW_HANDOFF_PARENT_DIR", known && parent.dir[0] ? parent.dir : NULL);
    }
    rs5_env("PW_LARGE_ADDRESS_AWARE", c.memory_4gb ? NULL : "0");
    rs5_env("WINE_PS5_SCHED", c.cpu_sharing ? "1" : NULL);
    rs5_env("CPU_TOPOLOGY", c.cpu_cores == 4 ? "4:0,1,2,3" : c.cpu_cores == 6 ? "6:0,1,2,3,4,5"
                            : c.cpu_cores == 8 ? "8:0,1,2,3,4,5,6,7" : NULL);
    rs5_env("WINE_PS5_SUD", c.direct_syscalls ? "1" : NULL);
    rs5_env("WINE_PS5_READ_VIEWS", c.read_files ? "1" : NULL);
    rs5_env("WINE_PS5_SPEAKERS", c.surround == 2 ? "8" : c.surround == 1 ? "6" : "2");
    {   /* A mod may bring .NET 5 or later: PC5's settings for it. */
        char folder[PC5_PATH];
        const char *off = prefix[0] && !pc5_game_folder(root, prefix, folder, sizeof(folder)) && pc5_dotnet_coreclr(folder) ? "0" : NULL;
        rs5_env("DOTNET_EnableWriteXorExecute", off);
        rs5_env("DOTNET_TieredCompilation", off);
        rs5_env("DOTNET_ReadyToRun", off);
    }
    /* What the player's env.txt says comes last. */
    set = pc5_game_env(root, prefix, names, sizeof(names));
    {   /* Folders a library's installer put in PATH (pc5/path.txt). */
        static char path[2048];
        path[0] = 0;
        redist_path(root, prefix, path, sizeof(path));
        rs5_env("WINEPATH", path[0] ? path : NULL);
    }
    if (set) say(game, "ReSkate 5 env.txt set=%d %s", set, names);
    if (set && ops->log_chunk && (strstr(names, "PW_NATIVE_PROFILE") || strstr(names, "PW_VK_RADV_PROFILE")))
        ops->log_chunk((size_t)16 << 20);
    say(game, "ReSkate 5 start %s high_refresh=%d frame_generation=%d fps_cap=%d graphics_memory=%d cores=%d speakers=%d",
        game->title, fast, generator, game->fps_cap, c.video_memory_full ? 0 : c.video_memory_mb, c.cpu_cores,
        c.surround == 2 ? 8 : c.surround == 1 ? 6 : 2);
}
