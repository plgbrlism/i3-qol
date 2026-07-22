#include "i3-tree.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char *jq_eval(const char *json, const char *filter)
{
    char tmpl[] = "/tmp/i3q.XXXXXX";
    int fd = mkstemp(tmpl);
    if (fd < 0) return NULL;
    write(fd, json, strlen(json));
    close(fd);

    char cmd[2048];
    snprintf(cmd, sizeof(cmd), "jq -r '%s' '%s' 2>/dev/null", filter, tmpl);
    FILE *fp = popen(cmd, "r");
    if (!fp) { unlink(tmpl); return NULL; }

    size_t cap = 4096, len = 0;
    char *buf = malloc(cap);
    if (!buf) { pclose(fp); unlink(tmpl); return NULL; }
    while (fgets(buf+len, (int)(cap-len), fp)) {
        len += strlen(buf+len);
        if (len == cap-1) { cap *= 2; buf = realloc(buf, cap); }
    }
    pclose(fp);
    unlink(tmpl);
    if (!len) { free(buf); return NULL; }
    if (buf[len-1]=='\n') buf[--len]='\0';
    return buf;
}

static long jq_long(const char *json, const char *filter)
{
    char *r = jq_eval(json, filter);
    if (!r) return 0;
    long v = strtol(r, NULL, 10);
    free(r);
    return v;
}

int get_focused(const char *tree, Con *c)
{
    memset(c, 0, sizeof(*c));

    /* focused node: id, width, height, fullscreen, floating */
    char *f = jq_eval(tree,
        "first(.. | objects | select(.focused==true)) | "
        "[.id, .rect.width, .rect.height, .fullscreen_mode, "
        "(if .type==\"floating_con\" then 1 "
        "elif (.floating // \"\") | test(\"_on\") then 1 "
        "else 0 end)] | @tsv");
    if (!f) return 0;

    char *tab;
    c->id = strtol(f, &tab, 10);
    if (*tab != '\t') { free(f); return 0; }
    c->width = strtol(tab+1, &tab, 10);
    if (*tab != '\t') { free(f); return 0; }
    c->height = strtol(tab+1, &tab, 10);
    if (*tab != '\t') { free(f); return 0; }
    c->fullscreen = (int)strtol(tab+1, &tab, 10);
    if (*tab != '\t') { free(f); return 0; }
    c->floating = (int)strtol(tab+1, NULL, 10);
    free(f);

    /* parent layout */
    char jq_f[256];
    snprintf(jq_f, sizeof(jq_f),
        "%ld as $fid | "
        "first(.. | objects | select(.nodes != null) | "
        "select(.nodes | map(.id) | index($fid)) | .layout)", c->id);
    char *lay = jq_eval(tree, jq_f);
    if (lay) { strncpy(c->parent_layout, lay, sizeof(c->parent_layout)-1); free(lay); }

    /* workspace */
    char ws_f[256];
    snprintf(ws_f, sizeof(ws_f),
        "%ld as $fid | "
        "first(.. | objects | select(.type==\"workspace\") | "
        "select(.. | objects? | select(.id==$fid)) | .num | tostring)", c->id);
    char *ws = jq_eval(tree, ws_f);
    if (ws) { strncpy(c->ws_num, ws, sizeof(c->ws_num)-1); free(ws); }
    else strcpy(c->ws_num, "-1");

    return c->id != 0;
}

int find_focused_id(const char *tree, long *id_out)
{
    *id_out = jq_long(tree, "first(.. | objects | select(.focused==true) | .id)");
    return *id_out != 0;
}

#define MAX_PATH 32

static long find_parent(const char *tree, long child_id)
{
    char jq_f[256];
    snprintf(jq_f, sizeof(jq_f),
        "%ld as $cid | "
        "first(.. | objects | select(.nodes != null) | "
        "select(.nodes | map(.id) | index($cid)) | .id)", child_id);
    return jq_long(tree, jq_f);
}

static long find_child_index(const char *tree, long parent_id, long child_id)
{
    char jq_f[512];
    snprintf(jq_f, sizeof(jq_f),
        "%ld as $pid | %ld as $cid | "
        "first(.. | objects | select(.id == $pid) | "
        ".nodes | to_entries[] | select(.value.id == $cid) | .key)",
        parent_id, child_id);
    return jq_long(tree, jq_f);
}

static long find_sibling(const char *tree, long parent_id, int target_idx)
{
    char jq_f[256];
    snprintf(jq_f, sizeof(jq_f),
        "%ld as $pid | "
        "first(.. | objects | select(.id == $pid) | .nodes[%d].id)",
        parent_id, target_idx);
    return jq_long(tree, jq_f);
}

static int node_count(const char *tree, long parent_id)
{
    char jq_f[256];
    snprintf(jq_f, sizeof(jq_f),
        "%ld as $pid | "
        "first(.. | objects | select(.id == $pid) | .nodes | length)", parent_id);
    return (int)jq_long(tree, jq_f);
}

int find_neighbor_id(const char *tree, const char *dir, long focused_id, long *neighbor_out)
{
    *neighbor_out = 0;

    /* build ancestor path: focused -> parent -> grandparent -> ... -> root */
    long path[MAX_PATH];
    int depth = 0;
    long cur = focused_id;
    while (cur && depth < MAX_PATH) {
        path[depth++] = cur;
        long parent = find_parent(tree, cur);
        if (!parent || parent == cur) break;
        cur = parent;
    }

    /* walk from closest ancestor to root */
    for (int i = 1; i < depth; i++) {
        long ancestor_id = path[i];

        /* get ancestor layout */
        char ljq[256];
        snprintf(ljq, sizeof(ljq),
            "%ld as $aid | first(.. | objects | select(.id == $aid) | .layout)",
            ancestor_id);
        char *layout = jq_eval(tree, ljq);
        if (!layout) continue;

        int horiz = strcmp(layout,"splith")==0 || strcmp(layout,"tabbed")==0;
        int vert  = strcmp(layout,"splitv")==0 || strcmp(layout,"stacked")==0;
        free(layout);

        int want_prev = (horiz && !strcmp(dir,"left")) || (vert && !strcmp(dir,"up"));
        int want_next = (horiz && !strcmp(dir,"right"))|| (vert && !strcmp(dir,"down"));
        if (!want_prev && !want_next) continue;

        long child_id = path[i-1];
        int idx = (int)find_child_index(tree, ancestor_id, child_id);
        int n = node_count(tree, ancestor_id);

        int target = -1;
        if (want_prev && idx > 0) target = idx - 1;
        if (want_next && idx < n - 1) target = idx + 1;
        if (target < 0) continue;

        long neighbor = find_sibling(tree, ancestor_id, target);
        if (neighbor) { *neighbor_out = neighbor; return 1; }
    }
    return 0;
}
