#include <stdio.h>
#include <string.h>

#if FEATURE_AUTOTILING
int run_autotiling(int argc, char **argv);
#endif
#if FEATURE_SWAP
int run_swap(int argc, char **argv);
#endif
#if FEATURE_RESIZE
int run_resize(int argc, char **argv);
#endif

static void usage(void) {
    puts("i3-qol - i3/sway  quality of life feats\n"
         "\nUsage: i3-qol <command> [options]\n"
         "\nCommands:\n"
#if FEATURE_AUTOTILING
         "  autotiling     dynamic window splitting.\n"
#endif
#if FEATURE_SWAP
         "  swap           swap places within the nearest window.\n"
#endif
#if FEATURE_RESIZE
         "  resize         resize floating window from center.\n"
#endif
         "  -h, --help     promise it's simple enough.");
}

int main(int argc, char *argv[])
{
    if (argc < 2) { usage(); return 1; }

    const char *cmd = argv[1];
    argc--; argv++;

    if (!strcmp(cmd,"-h")||!strcmp(cmd,"--help")) { usage(); return 0; }

#if FEATURE_AUTOTILING
    if (!strcmp(cmd,"autotiling")) return run_autotiling(argc, argv);
#endif
#if FEATURE_SWAP
    if (!strcmp(cmd,"swap")) return run_swap(argc, argv);
#endif
#if FEATURE_RESIZE
    if (!strcmp(cmd,"resize")) return run_resize(argc, argv);
#endif

    fprintf(stderr,"Unknown command: %s\n",cmd);
    usage();
    return 1;
}
