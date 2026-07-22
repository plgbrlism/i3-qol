#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../i3-ipc.h"
#include "../i3-tree.h"

static void usage(void)
{
    puts("i3-qol resize — resize floating window from center\n"
         "\nUsage: i3-qol resize <grow|shrink> [top|bottom|left|right]... [OPTIONS]\n"
         "\nOptions:\n"
         "  -p, --pixel-size N            pixels per side [default: 20]\n"
         "  -h                            this help\n"
         "\nSides:\n"
         "  top bottom left right         which edges expand (omit for all 4)\n"
         "\nExamples:\n"
         "  i3-qol resize grow            # center resize (all 4 sides)\n"
         "  i3-qol resize shrink -p 10    # shrink center by 10\n"
         "  i3-qol resize grow top left   # expand top-left corner\n"
         "  i3-qol resize shrink right -p 5");
}

int run_resize(int argc, char *argv[])
{
    const char *dir = NULL;
    int step = 20;
    int has_left=0, has_right=0, has_top=0, has_bottom=0;
    int n_sides = 0;

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-h")) {
            usage(); return 0;
        } else if (!strcmp(argv[i], "-p") || !strcmp(argv[i], "--pixel-size")) {
            if (i + 1 >= argc) { fprintf(stderr, "-p needs a value\n"); return 1; }
            step = atoi(argv[++i]);
            if (step <= 0) { fprintf(stderr, "pixel-size must be > 0\n"); return 1; }
        } else if (!dir) {
            dir = argv[i];
        } else if (strcmp(argv[i], "all") == 0) {
            continue; // same as default
        } else if (strcmp(argv[i], "left") == 0) {
            if (has_left) { fprintf(stderr, "duplicate side: left\n"); return 1; }
            has_left = 1; n_sides++;
        } else if (strcmp(argv[i], "right") == 0) {
            if (has_right) { fprintf(stderr, "duplicate side: right\n"); return 1; }
            has_right = 1; n_sides++;
        } else if (strcmp(argv[i], "top") == 0) {
            if (has_top) { fprintf(stderr, "duplicate side: top\n"); return 1; }
            has_top = 1; n_sides++;
        } else if (strcmp(argv[i], "bottom") == 0) {
            if (has_bottom) { fprintf(stderr, "duplicate side: bottom\n"); return 1; }
            has_bottom = 1; n_sides++;
        } else {
            fprintf(stderr, "Unknown argument: %s\n", argv[i]);
            return 1;
        }
    }

    if (!dir || (strcmp(dir,"grow") && strcmp(dir,"shrink"))) {
        usage(); return 1;
    }

    if (n_sides == 4) {
        fprintf(stderr, "Error: specifying all 4 sides is redundant. "
                "Omit sides for default (center resize) or use 'all'.\n");
        return 1;
    }

    char sock[256]={0};
    if (resolve_socket_path(sock,sizeof(sock))<0) {
        fprintf(stderr,"Cannot find i3 socket\n"); return 1;
    }
    int fd = connect_i3(sock);
    if (fd<0) { fprintf(stderr,"Cannot connect\n"); return 1; }

    i3_send(fd, I3_MSG_GET_TREE, NULL);
    char *tree = i3_recv(fd, NULL);
    if (!tree) { close(fd); return 1; }

    Con con;
    if (!get_focused(tree, &con)) {
        free(tree); close(fd); return 1;
    }
    free(tree);

    if (!con.floating) { close(fd); return 0; }

    int s = (strcmp(dir,"grow")==0) ? step : -step;
    int half = s/2;
    long dx=0, dy=0, dw=0, dh=0;

    if (n_sides == 0) {
        dw = s; dh = s; dx = -half; dy = -half;
    } else {
        if (has_left)  { dw += s; dx -= s; }
        if (has_right) { dw += s; }
        if (has_top)   { dh += s; dy -= s; }
        if (has_bottom){ dh += s; }
    }

    long new_w = con.width  + dw;
    long new_h = con.height + dh;
    long new_x = con.x + dx;
    long new_y = con.y + dy;

    if (new_w < 1) new_w = 1;
    if (new_h < 1) new_h = 1;

    char cmd[256];
    snprintf(cmd, sizeof(cmd),
             "resize set width %ld px height %ld px;"
             " move position %ld px %ld px",
             new_w, new_h, new_x, new_y);
    i3_send(fd, I3_MSG_COMMAND, cmd);
    char *reply = i3_recv(fd, NULL);
    free(reply);
    close(fd);
    return 0;
}
