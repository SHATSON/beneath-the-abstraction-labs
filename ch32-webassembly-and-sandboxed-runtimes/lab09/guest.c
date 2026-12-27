/* guest.c - the C implementation of lab:text/analyze. wit-bindgen generated plugin.h/plugin.c
 * (the canonical-ABI glue); we only write the two functions the interface declares.
 * Build: clang --target=wasm32-wasi -mexec-model=reactor -O2 -o guest.wasm guest.c plugin.c \
 *          plugin_component_type.o
 *        wasm-tools component new guest.wasm -o ../c.component.wasm */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "plugin.h"

void exports_lab_text_analyze_analyze(plugin_string_t *text, exports_lab_text_analyze_stats_t *ret) {
    const uint8_t *s = text->ptr; size_t n = text->len;
    uint32_t words = 0, chars = 0; size_t best = 0, best_at = 0;
    for (size_t i = 0; i < n; ) {
        while (i < n && isspace(s[i])) i++;
        size_t start = i;
        while (i < n && !isspace(s[i])) i++;
        if (i > start) { words++; if (i - start > best) { best = i - start; best_at = start; } }
    }
    for (size_t i = 0; i < n; i++) chars += (s[i] & 0xC0) != 0x80;   /* count UTF-8 code points */
    ret->words = words; ret->chars = chars;
    plugin_string_dup_n(&ret->longest, (const char *)s + best_at, best);
    plugin_string_free(text);                         /* the guest owns its argument */
}

void exports_lab_text_analyze_shout(plugin_string_t *text, plugin_string_t *ret) {
    const char *suffix = "! (from C)";
    size_t n = text->len, m = strlen(suffix);
    char *out = malloc(n + m);
    for (size_t i = 0; i < n; i++) out[i] = toupper(text->ptr[i]);
    memcpy(out + n, suffix, m);
    ret->ptr = (uint8_t *)out; ret->len = n + m;
    plugin_string_free(text);
}
