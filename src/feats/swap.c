#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../i3-ipc.h"
#include "../i3-tree.h"

static void usage(void) {
    puts("i3-qol swap — swap focused window with neighbor\n"
         "\nUsage: i3-qol swap <left|right|up|down>");
}

int run_swap(int argc, char *argv[])
{
    if (argc != 2 || !strcmp(argv[1],"-h") || !strcmp(argv[1],"--help")) {
        usage(); return argc!=2;
    }

    const char *dir = argv[1];
    if (strcmp(dir,"left")!=0 && strcmp(dir,"right")!=0 &&
        strcmp(dir,"up")!=0   && strcmp(dir,"down")!=0) {
        fprintf(stderr,"Invalid direction: %s\n",dir);
        return 1;
    }

    char *tree = i3_msg_tree();
    if (!tree) { fprintf(stderr,"Cannot get i3 tree (is i3 running?)\n"); return 1; }

    long focused_id=0, neighbor_id=0;
    if (!find_focused_id(tree, &focused_id)) {
        free(tree);
        fprintf(stderr,"No focused window\n");
        return 1;
    }

    if (!find_neighbor_id(tree, dir, focused_id, &neighbor_id)) {
        free(tree);
        return 0;
    }
    free(tree);

    char cmd[128];
    snprintf(cmd,sizeof(cmd),
             "[con_id=%ld] swap container with con_id %ld",
             focused_id, neighbor_id);
    char *r = i3_msg_cmd(cmd);
    free(r);
    return 0;
}
