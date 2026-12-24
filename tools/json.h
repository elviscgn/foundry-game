// Reads a JSON file into a tree. Just enough for the map files the Earth is made from.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Json { char type; double n; char *s, *key; struct Json *kid, *next; } Json; // type: 'n' number, 's' text, '[' list, '{' object, 'l' true, false or null
static void stop(const char *why, const char *what) { fprintf(stderr, "%s: %s\n", what, why); exit(1); }
static char *read_all(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb"); if (!f) stop("can't open", path); fseek(f, 0, SEEK_END); *n = (size_t)ftell(f); rewind(f);
    char *b = malloc(*n + 1); if (!b || fread(b, 1, *n, f) != *n) stop("can't read", path); fclose(f); b[*n] = 0; return b;
}
static void json_space(char **p) { while (**p == ' ' || **p == '\n' || **p == '\t' || **p == '\r') ++*p; }
static char *json_text(char **p) { // turned into UTF-8 in place: it never gets longer
    char *q = ++*p, *o = q; const char *start = q;
    for (; *q != '"'; q++) { if (!*q) stop("text without an end", "JSON"); if (*q != '\\') { *o++ = *q; continue; }
        q++; if (*q == 'n') *o++ = '\n'; else if (*q == 't') *o++ = '\t'; else if (*q != 'u') *o++ = *q;
        else { char h[5] = {q[1], q[2], q[3], q[4], 0}; const unsigned c = (unsigned)strtoul(h, 0, 16); q += 4; if (c < 128) *o++ = (char)c; else if (c < 2048) { *o++ = (char)(192 | c >> 6); *o++ = (char)(128 | (c & 63)); } else { *o++ = (char)(224 | c >> 12); *o++ = (char)(128 | (c >> 6 & 63)); *o++ = (char)(128 | (c & 63)); } } }
    *p = q + 1; *o = 0; return (char *)start;
}
static Json *json_any(char **p) {
    static Json *pool; static size_t left; if (!left) { left = 65536; pool = calloc(left, sizeof *pool); if (!pool) stop("no memory", "JSON"); } Json *j = pool++; left--;
    json_space(p); const char c = **p;
    if (c == '"') { j->type = 's'; j->s = json_text(p); }
    else if (c == '[' || c == '{') { j->type = c; Json **to = &j->kid; ++*p;
        for (;;) { json_space(p); if (**p == ',') { ++*p; continue; } if (**p == ']' || **p == '}') { ++*p; break; } if (!**p) stop("list without an end", "JSON");
            char *key = 0; if (c == '{') { key = json_text(p); json_space(p); if (**p != ':') stop("no : after a name", "JSON"); ++*p; } Json *k = json_any(p); k->key = key; *to = k; to = &k->next; } }
    else if (c == '-' || (c >= '0' && c <= '9')) { j->type = 'n'; j->n = strtod(*p, p); }
    else { j->type = 'l'; j->n = c == 't'; while (**p >= 'a' && **p <= 'z') ++*p; if (**p == c) stop("something odd", "JSON"); }
    return j;
}
static Json *json_read(const char *path) { size_t n; char *b = read_all(path, &n); return json_any(&b); }
static Json *json_get(const Json *j, const char *key) { for (Json *k = j->kid; k; k = k->next) if (k->key && !strcmp(k->key, key)) return k; stop("not in the file", key); return 0; }
