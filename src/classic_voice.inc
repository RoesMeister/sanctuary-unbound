/* English Classic MPQs include UTF-16 NPC scripts with wave paths, but
   no D2R voice metadata. Match unambiguous dialogue prefixes locally. */
typedef struct {
    char text[41];
    int row;
} VoicePrefix;

static int voice_prefix_cmp(const void *a, const void *b)
{
    return strcmp(((const VoicePrefix *)a)->text, ((const VoicePrefix *)b)->text);
}

static int voice_prefix(VoicePrefix *key, const char *text)
{
    int len = 0;
    for (; text && *text && len < 40; ++text) {
        int c = tolower((unsigned char)*text);
        if (c >= 'a' && c <= 'z')
            key->text[len++] = (char)c;
    }
    key->text[len] = 0;
    return len;
}

static void classic_scripts(void)
{
    VoicePrefix *keys = calloc(s_count, sizeof *keys);
    if (!keys)
        return;
    int count = 0, mapped = 0;
    for (int i = 0; i < s_count; ++i) {
        if (voice_prefix(&keys[count], s_entries[i].text) >= 16)
            keys[count++].row = i;
    }
    qsort(keys, count, sizeof *keys, voice_prefix_cmp);
    for (int act = 1; act <= 5; ++act) {
        char doc[80];
        snprintf(doc, sizeof doc, "data/local/docs/eng/a%dnpc.txt", act);
        size_t size;
        uint8_t *raw = fs_read(doc, &size);
        if (!raw || size < 4 || raw[0] != 255 || raw[1] != 254) {
            free(raw);
            continue;
        }
        char *text = (char *)raw;
        size_t len = 0;
        for (size_t j = 2; j + 1 < size; j += 2)
            text[len++] = raw[j+1] || !raw[j] || raw[j] > 127 ? ' ' : (char)raw[j];
        text[len] = 0;
        for (char *line = text, *next; line && *line; line = next) {
            next = strchr(line, '\n');
            if (!next)
                break;
            *next++ = 0;
            while (*line == '/' || isspace((unsigned char)*line)) ++line;
            if (!strncasecmp(line, "wave:", 5)) line += 5;
            while (isspace((unsigned char)*line)) ++line;
            if (strncasecmp(line, "act", 3)) continue;
            for (char *c = line; *c; ++c)
                *c = *c == '\\' ? '/' : (char)tolower((unsigned char)*c);
            char *ext = strstr(line, ".wav");
            if (!ext || strstr(line, "..") || strchr(line, ':')) continue;
            *ext = 0;
            char path[160];
            if (snprintf(path, sizeof path, "data/local/sfx/%s.flac", line) >= (int)sizeof path)
                continue;
            char *end = strchr(next, '\n');
            if (end) *end = 0;
            VoicePrefix key;
            int n = voice_prefix(&key, next);
            if (end) *end = '\n';
            if (n < 16) continue;
            int lo = 0, hi = count;
            while (lo < hi) {
                int mid = (lo + hi) / 2;
                if (strcmp(keys[mid].text, key.text) < 0) lo = mid + 1;
                else hi = mid;
            }
            if (lo == count || strncmp(keys[lo].text, key.text, n) ||
                (lo+1 < count && !strncmp(keys[lo+1].text, key.text, n)))
                continue;
            Entry *e = &s_entries[keys[lo].row];
            if (!e->classic_voice && fs_exists(path)) {
                e->classic_voice = strdup(path);
                if (e->classic_voice) ++mapped;
            }
        }
        free(raw);
    }
    free(keys);
    fprintf(stderr, "Classic audio: %d dialogue paths matched\n", mapped);
}
