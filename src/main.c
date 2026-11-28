/*
 * main.c — the Metal Slug player.
 *
 * Everything hardware-related lives in neogeorecomp. This file hands the
 * runtime the ROM set and the table of recompiled routines that
 * mslug_recomp generated from the user's own dump at build time (never
 * committed; see README.md). Without that table the runtime interprets.
 */
#include "game.h"
#ifdef __3DS__
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#endif

#ifdef MSLUG_HAVE_RECOMP
extern const ng_func_entry_t ng_recomp_table[];
extern const size_t ng_recomp_count;
#endif

int main(int argc, char **argv) {
#ifdef __3DS__
    /* No command line on a 3DS: args.txt beside the .3dsx gives one (tests), log.txt the log;
     * the ROMs are in roms/ there. */
    static char buf[4096], *av[64];
    chdir("sdmc:/3ds/metalslug/");
    freopen("log.txt", "w", stderr);
    setvbuf(stderr, NULL, _IONBF, 0);
    argc = 0; argv = av; av[argc++] = "metalslug";
    FILE *f = fopen("args.txt", "r");
    if (f) {
        buf[fread(buf, 1, sizeof buf - 1, f)] = 0;
        fclose(f);
        for (char *t = strtok(buf, " \t\r\n"); t && argc < 63; t = strtok(NULL, " \t\r\n")) av[argc++] = t;
    }
#endif
#ifdef MSLUG_HAVE_RECOMP
    return ng_main(argc, argv, &k_mslug, ng_recomp_table, ng_recomp_count);
#else
    return ng_main(argc, argv, &k_mslug, NULL, 0);
#endif
}
