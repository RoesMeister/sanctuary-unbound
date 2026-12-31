/* Stored ZIP entries are byte ranges. Each reader opens an independent handle. */
typedef struct {
    char *name;
    uint64_t local, size;
} ZipEntry;

static ZipEntry *s_zip_entries;
static size_t s_zip_count;
static uint64_t s_zip_directory;
static char s_zip_path[sizeof s_root + 16];

static uint16_t zip_u16(const unsigned char *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static uint32_t zip_u32(const unsigned char *p)
{
    return zip_u16(p) | (uint32_t)zip_u16(p + 2) << 16;
}

static uint64_t zip_u64(const unsigned char *p)
{
    return zip_u32(p) | (uint64_t)zip_u32(p + 4) << 32;
}

static int zip_entry_sizes(const unsigned char *extra, unsigned extra_len,
                           uint64_t *size, uint64_t *stored, uint64_t *local)
{
    if (*size != UINT32_MAX && *stored != UINT32_MAX && *local != UINT32_MAX)
        return 1;
    while (extra_len >= 4) {
        unsigned kind = zip_u16(extra), len = zip_u16(extra + 2);
        extra += 4;
        extra_len -= 4;
        if (len > extra_len)
            return 0;
        if (kind == 1) {
            uint64_t *fields[] = { size, stored, local };
            for (unsigned i = 0; i < sizeof fields / sizeof *fields; i++) {
                if (*fields[i] != UINT32_MAX)
                    continue;
                if (len < 8)
                    return 0;
                *fields[i] = zip_u64(extra);
                extra += 8;
                len -= 8;
            }
            return 1;
        }
        extra += len;
        extra_len -= len;
    }
    return 0;
}

static int zip_seek(FILE *f, int64_t offset, int origin)
{
#ifdef _WIN32
    return _fseeki64(f, offset, origin);
#else
    return fseeko(f, (off_t)offset, origin);
#endif
}

static int64_t zip_tell(FILE *f)
{
#ifdef _WIN32
    return _ftelli64(f);
#else
    return ftello(f);
#endif
}

static void fs_key(const char *path, char *key, size_t cap)
{
    size_t i = 0;
    for (; path[i] && i + 1 < cap; i++)
        key[i] = path[i] == '\\' ? '/' : (char)tolower((unsigned char)path[i]);
    key[i] = 0;
}

static int zip_compare(const void *a, const void *b)
{
    return strcmp(((const ZipEntry *)a)->name, ((const ZipEntry *)b)->name);
}

static int zip_index(FILE *f)
{
    if (zip_seek(f, 0, SEEK_END) != 0)
        return 0;
    int64_t length = zip_tell(f);
    if (length < 22)
        return 0;

    /* The packer writes a single-disk archive without an archive comment. */
    unsigned char end[22];
    if (zip_seek(f, -22, SEEK_END) != 0 || fread(end, 1, sizeof end, f) != sizeof end ||
        zip_u32(end) != 0x06054b50 || zip_u16(end + 4) || zip_u16(end + 6) ||
        zip_u16(end + 8) != zip_u16(end + 10) || zip_u16(end + 20))
        return 0;
    uint64_t count = zip_u16(end + 10), directory_size = zip_u32(end + 12);
    s_zip_directory = zip_u32(end + 16);
    uint64_t directory_end = (uint64_t)length - sizeof end;
    if (count == UINT16_MAX || directory_size == UINT32_MAX || s_zip_directory == UINT32_MAX) {
        unsigned char locator[20], wide[56];
        if (directory_end < sizeof locator ||
            zip_seek(f, -(int64_t)(sizeof end + sizeof locator), SEEK_END) != 0 ||
            fread(locator, 1, sizeof locator, f) != sizeof locator ||
            zip_u32(locator) != 0x07064b50 || zip_u32(locator + 4) || zip_u32(locator + 16) != 1)
            return 0;
        directory_end = zip_u64(locator + 8);
        if (directory_end > (uint64_t)length - sizeof end - sizeof locator ||
            (uint64_t)length - sizeof end - sizeof locator - directory_end < sizeof wide ||
            zip_seek(f, directory_end, SEEK_SET) != 0 || fread(wide, 1, sizeof wide, f) != sizeof wide ||
            zip_u32(wide) != 0x06064b50 || zip_u64(wide + 4) < 44 ||
            zip_u32(wide + 16) || zip_u32(wide + 20) || zip_u64(wide + 24) != zip_u64(wide + 32))
            return 0;
        count = zip_u64(wide + 32);
        directory_size = zip_u64(wide + 40);
        s_zip_directory = zip_u64(wide + 48);
    }
    if (!count || count > 1000000 || s_zip_directory > directory_end ||
        directory_size != directory_end - s_zip_directory ||
        zip_seek(f, s_zip_directory, SEEK_SET) != 0)
        return 0;

    s_zip_entries = calloc(count, sizeof *s_zip_entries);
    if (!s_zip_entries)
        return 0;
    uint64_t remaining = directory_size;
    for (uint64_t i = 0; i < count; i++) {
        unsigned char header[46];
        if (remaining < sizeof header || fread(header, 1, sizeof header, f) != sizeof header ||
            zip_u32(header) != 0x02014b50 || zip_u16(header + 34))
            return 0;
        unsigned name_len = zip_u16(header + 28);
        unsigned extra_len = zip_u16(header + 30), comment_len = zip_u16(header + 32);
        unsigned skip = extra_len + comment_len;
        uint64_t size = zip_u32(header + 24), stored = zip_u32(header + 20), local = zip_u32(header + 42);
        char name[1024], key[1024];
        if (!name_len || name_len >= sizeof name || name_len + skip > remaining - sizeof header ||
            fread(name, 1, name_len, f) != name_len || memchr(name, 0, name_len))
            return 0;
        if (size == UINT32_MAX || stored == UINT32_MAX || local == UINT32_MAX) {
            unsigned char extra[UINT16_MAX];
            if (fread(extra, 1, extra_len, f) != extra_len ||
                !zip_entry_sizes(extra, extra_len, &size, &stored, &local) ||
                zip_seek(f, comment_len, SEEK_CUR) != 0)
                return 0;
        } else if (zip_seek(f, skip, SEEK_CUR) != 0) {
            return 0;
        }
        remaining -= sizeof header + name_len + skip;
        name[name_len] = 0;
        fs_key(name, key, sizeof key);
        if (key[name_len - 1] == '/' || strncmp(key, "data/", 5) != 0)
            continue;
        if ((zip_u16(header + 8) & 1) || zip_u16(header + 10) ||
            stored != size || local > s_zip_directory || s_zip_directory - local < 30 ||
            size > s_zip_directory - local - 30)
            return 0;
        ZipEntry *entry = &s_zip_entries[s_zip_count++];
        entry->name = malloc(name_len + 1);
        if (!entry->name)
            return 0;
        memcpy(entry->name, key, name_len + 1);
        entry->local = local;
        entry->size = size;
    }
    if (remaining || !s_zip_count)
        return 0;
    qsort(s_zip_entries, s_zip_count, sizeof *s_zip_entries, zip_compare);
    for (size_t i = 1; i < s_zip_count; i++)
        if (strcmp(s_zip_entries[i - 1].name, s_zip_entries[i].name) == 0)
            return 0;
    return 1;
}

static void zip_clear(void)
{
    for (size_t i = 0; i < s_zip_count; i++)
        free(s_zip_entries[i].name);
    free(s_zip_entries);
    s_zip_entries = NULL;
    s_zip_count = 0;
}

static void zip_load(void)
{
    zip_clear();
    snprintf(s_zip_path, sizeof s_zip_path, "%s/data.zip", s_root);
    FILE *f = fopen(s_zip_path, "rb");
    if (!f)
        return;
    int loaded = zip_index(f);
    fclose(f);
    if (!loaded) {
        fprintf(stderr, "data.zip: invalid or unsupported game data archive\n");
        for (size_t i = 0; i < s_zip_count; i++)
            free(s_zip_entries[i].name);
        free(s_zip_entries);
        s_zip_entries = NULL;
        s_zip_count = 0;
    }
}

static const ZipEntry *zip_entry(const char *key)
{
    if (!s_zip_count)
        return NULL;
    ZipEntry target = { .name = (char *)key };
    return bsearch(&target, s_zip_entries, s_zip_count, sizeof *s_zip_entries, zip_compare);
}

static FILE *zip_open(const ZipEntry *entry, int64_t *offset)
{
    FILE *f = fopen(s_zip_path, "rb");
    if (!f)
        return NULL;
    unsigned char header[30];
    if (zip_seek(f, entry->local, SEEK_SET) == 0 && fread(header, 1, sizeof header, f) == sizeof header &&
        zip_u32(header) == 0x04034b50 && !(zip_u16(header + 6) & 1) && !zip_u16(header + 8)) {
        unsigned name_len = zip_u16(header + 26);
        char name[1024], key[1024];
        uint64_t start = entry->local + sizeof header + name_len + zip_u16(header + 28);
        if (name_len && name_len < sizeof name && start <= s_zip_directory &&
            entry->size <= s_zip_directory - start &&
            fread(name, 1, name_len, f) == name_len && !memchr(name, 0, name_len)) {
            name[name_len] = 0;
            fs_key(name, key, sizeof key);
            *offset = start;
            if (!strcmp(key, entry->name) && zip_seek(f, *offset, SEEK_SET) == 0)
                return f;
        }
    }
    fclose(f);
    return NULL;
}
