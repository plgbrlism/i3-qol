#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>

#include "../i3-ipc.h"
#include "../i3-tree.h"

#define MAX_WORKSPACES 67

static int    g_debug = 0;
static int    g_workspaces[MAX_WORKSPACES];
static int    g_nworkspaces = 0;
static char   g_layout[32] = "fibonacci";

static int read_all(int fd, void *buf, size_t n)
{
    char *p = buf;
    while (n) { ssize_t r = read(fd,p,n); if(r<=0) return -1; p+=r; n-=(size_t)r; }
    return 0;
}

static char *evt_recv(int fd, uint32_t *type_out)
{
    typedef struct __attribute__((packed)) { char m[6]; uint32_t l; uint32_t t; } Hdr;
    Hdr hdr;
    if (read_all(fd, &hdr, sizeof(hdr)) < 0) return NULL;
    if (type_out) *type_out = hdr.t;
    char *buf = malloc(hdr.l + 1);
    if (!buf) return NULL;
    if (hdr.l && read_all(fd, buf, hdr.l) < 0) { free(buf); return NULL; }
    buf[hdr.l] = '\0';
    return buf;
}

static void do_autotile(void)
{
    char *tree = i3_msg_tree();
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
        char *r = i3_msg_cmd(want);
        free(r);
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

    int evt_fd = i3_subscribe("[\"window\",\"mode\"]");
    if (evt_fd < 0) {
        fprintf(stderr, "Cannot subscribe to i3 events (is i3 running?)\n");
        return 1;
    }

    fprintf(stderr, "autotiling started  mode=%s  workspaces=%s\n",
            g_layout, g_nworkspaces ? "filtered" : "all");

    for (;;) {
        uint32_t etype;
        char *ev = evt_recv(evt_fd, &etype);
        if (!ev) {
            fprintf(stderr, "Lost i3 connection.\n");
            break;
        }
        if (etype == I3_EVENT_WINDOW || etype == I3_EVENT_MODE) {
            do_autotile();
        }
        free(ev);
    }

    close(evt_fd);
    return 0;
}
