#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../i3-ipc.h"
#include "../i3-tree.h"

#define MAX_WORKSPACES 67

static int    g_debug = 0;
static int    g_workspaces[MAX_WORKSPACES];
static int    g_nworkspaces = 0;
static char   g_socket_path[256] = {0};
static char   g_layout[32] = "fibonacci";

static void do_autotile(int cmd_fd)
{
    int tfd = connect_i3(g_socket_path);
    if (tfd<0) return;
    i3_send(tfd, I3_MSG_GET_TREE, NULL);
    char *tree = i3_recv(tfd, NULL);
    close(tfd);
    if (!tree) return;

    Con con;
    if (!get_focused(tree, &con)) {
        if (g_debug) fprintf(stderr, "Debug: no focused container\n");
        free(tree);
        return;
    }
    free(tree);

    if (g_nworkspaces > 0) {
        int ok = 0;
        int ws = atoi(con.ws_num);
        for (int i = 0; i < g_nworkspaces; i++) {
            if (g_workspaces[i] == ws) { ok = 1; break; }
        }
        if (!ok) {
            if (g_debug) fprintf(stderr, "Debug: ws %s filtered out\n", con.ws_num);
            return;
        }
    }

    /* Skip floating / stacked / tabbed / fullscreen */
    if (con.floating || con.fullscreen == 1 ||
        strcmp(con.parent_layout, "stacked") == 0 ||
        strcmp(con.parent_layout, "tabbed") == 0) {
        if (g_debug) {
            fprintf(stderr, "Debug: skip float=%d stack=%d tab=%d fs=%d\n",
                    con.floating,
                    strcmp(con.parent_layout, "stacked") == 0,
                    strcmp(con.parent_layout, "tabbed") == 0,
                    con.fullscreen);
        }
        return;
    }

    if (con.width <= 0 || con.height <= 0) return;

    const char *want;
    if (strcmp(g_layout, "master") == 0) {
        want = (con.depth >= 1) ? "splitv" : "splith";
    } else if (strcmp(g_layout, "columns") == 0) {
        want = (con.height > (con.width * 2.0)) ? "splitv" : "splith";
    } else if (strcmp(g_layout, "bsp") == 0) {
        want = (con.height > con.width) ? "splitv" : "splith";
    } else {
        const double ratio = (strcmp(g_layout, "fibonacci") == 0) ? 1.618 : 1.0;
        want = ((double)con.height > (double)con.width / ratio) ? "splitv" : "splith";
    }

    if (strcmp(want, con.parent_layout) != 0) {
        if (g_debug) {
            fprintf(stderr, "Debug: [ws=%s d=%d mode=%s] %s->%s  w=%ld h=%ld\n",
                    con.ws_num, con.depth, g_layout,
                    con.parent_layout, want,
                    con.width, con.height);
        }
        i3_send(cmd_fd, I3_MSG_COMMAND, want);
        char *reply = i3_recv(cmd_fd, NULL);
        free(reply);
    }
}

static int valid_mode(const char *m)
{
    return !strcmp(m, "fibonacci") || !strcmp(m, "bsp") ||
           !strcmp(m, "master")    || !strcmp(m, "columns");
}

static void usage(void)
{
    puts("i3-qol autotiling — dynamic window splitting for i3 & sway\n"
         "\nUsage: i3-qol autotiling [OPTIONS]\n"
         "\nOptions:\n"
         "  -d              debug output to stderr\n"
         "  -w <n> [n...]   apply to workspace/s <n...> only\n"
         "  -m <mode>       layout mode: fibonacci|bsp|master|columns\n"
         "                  [default: fibonacci]\n"
         "  -h              dont need it, its easy enough alr...\n"
         "\nLayouts:\n"
         "  fibonacci   - the golden ratio ;>\n"
         "  bsp         - binary space partition\n"
         "  master      - master-stack\n"
         "  columns     - columns\n"
         "\nExamples:\n"
         "  i3-qol autotiling                  # fibonacci mode (default)\n"
         "  i3-qol autotiling -m bsp           # binary space partition\n"
         "  i3-qol autotiling -m master        # master-stack layout\n"
         "  i3-qol autotiling -w 1 2 3         # apply to workspaces 1-3\n"
         "  i3-qol autotiling -d -m columns    # debug columns mode");
}

int run_autotiling(int argc, char *argv[])
{
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-d") || !strcmp(argv[i], "--debug")) {
            g_debug = 1;
        } else if (!strcmp(argv[i], "-w") || !strcmp(argv[i], "--workspaces")) {
            while (i + 1 < argc && argv[i + 1][0] != '-' && g_nworkspaces < MAX_WORKSPACES) {
                g_workspaces[g_nworkspaces++] = atoi(argv[++i]);
            }
        } else if ((!strcmp(argv[i], "-m") || !strcmp(argv[i], "--mode")) && i + 1 < argc) {
            const char *m = argv[++i];
            if (!valid_mode(m)) {
                fprintf(stderr, "Unknown mode: %s (expected fibonacci|bsp|master|columns)\n", m);
                usage();
                return 1;
            }
            strncpy(g_layout, m, sizeof(g_layout) - 1);
            g_layout[sizeof(g_layout) - 1] = '\0';
        } else if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) {
            usage();
            return 0;
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            usage();
            return 1;
        }
    }

    if (resolve_socket_path(g_socket_path, sizeof(g_socket_path)) < 0) {
        fprintf(stderr, "Cannot find i3 socket (is i3 running?)\n");
        return 1;
    }
    if (g_debug) fprintf(stderr, "Debug: socket=%s\n", g_socket_path);

    int cmd_fd = connect_i3(g_socket_path);
    if (cmd_fd < 0) {
        fprintf(stderr, "Cannot connect to i3 socket\n");
        return 1;
    }

    int evt_fd = connect_i3(g_socket_path);
    if (evt_fd < 0) {
        fprintf(stderr, "Cannot open event connection\n");
        close(cmd_fd);
        return 1;
    }

    i3_send(evt_fd, I3_MSG_SUBSCRIBE, "[\"window\",\"mode\"]");
    char *sub = i3_recv(evt_fd, NULL);
    if (g_debug) fprintf(stderr, "Subscribe: %s\n", sub ? sub : "(null)");
    free(sub);

    fprintf(stderr, "autotiling started  mode=%s  workspaces=%s\n",
            g_layout, g_nworkspaces ? "filtered" : "all");

    for (;;) {
        uint32_t etype;
        char *ev = i3_recv(evt_fd, &etype);
        if (!ev) {
            fprintf(stderr, "Lost i3 connection.\n");
            break;
        }
        if (etype == I3_EVENT_WINDOW || etype == I3_EVENT_MODE) {
            do_autotile(cmd_fd);
        }
        free(ev);
    }

    close(cmd_fd);
    close(evt_fd);
    return 0;
}
