/* Included by video.c. One bounded queue keeps pipe writes off the game thread. */
#ifndef __EMSCRIPTEN__
#include <sys/stat.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#else
#include <signal.h>
#endif

enum {
    REC_WIDTH = 640, REC_HEIGHT = 480, REC_FPS = 25,
    REC_PCM = AUDIO_RATE / REC_FPS, REC_BYTES = REC_WIDTH * REC_HEIGHT * 3,
    REC_QUEUE = 16, REC_TARGET_BYTES = 49000000, REC_MAX_BYTES = 50000000
};

typedef struct {
    uint8_t bgr[REC_BYTES];
    int16_t pcm[REC_PCM * 2];
} RecordingFrame;

static struct {
    SDL_Thread *thread;
    SDL_mutex *mutex;
    SDL_cond *changed;
    SDL_atomic_t state;
    RecordingFrame *frames;
    uint32_t *source;
    unsigned head, queued;
    uint32_t next;
    int reason;
#ifdef __ANDROID__
    int height;
#endif
    char file[128], partial[144];
} s_record;

#ifndef __ANDROID__
static int recording_chunk(FILE *pipe, const char tag[4], const void *data, uint32_t size)
{
    uint8_t length[4] = { size, size >> 8, size >> 16, size >> 24 };
    return fwrite(tag, 1, 4, pipe) == 4 && fwrite(length, 1, 4, pipe) == 4 &&
           fwrite(data, 1, size, pipe) == size;
}

#define REC_FOURCC(a, b, c, d) ((uint32_t)(a) | (uint32_t)(b) << 8 | (uint32_t)(c) << 16 | (uint32_t)(d) << 24)

static int recording_header(FILE *pipe)
{
    /* A streaming AVI container passes raw picture and PCM through the same pipe.
       Unbounded RIFF and movi sizes let FFmpeg read it as packets arrive. */
    static const uint32_t words[] = {
        REC_FOURCC('R','I','F','F'), UINT32_MAX, REC_FOURCC('A','V','I',' '),
        REC_FOURCC('L','I','S','T'), 292, REC_FOURCC('h','d','r','l'),
        REC_FOURCC('a','v','i','h'), 56,
        1000000 / REC_FPS, REC_BYTES * REC_FPS + AUDIO_RATE * 4, 0, 0x100, 0, 0, 2, REC_BYTES,
        REC_WIDTH, REC_HEIGHT, 0, 0, 0, 0,
        REC_FOURCC('L','I','S','T'), 116, REC_FOURCC('s','t','r','l'),
        REC_FOURCC('s','t','r','h'), 56,
        REC_FOURCC('v','i','d','s'), REC_FOURCC('D','I','B',' '), 0, 0, 0, 1, REC_FPS, 0, 0, REC_BYTES,
        UINT32_MAX, 0, 0, REC_HEIGHT << 16 | REC_WIDTH,
        REC_FOURCC('s','t','r','f'), 40,
        40, REC_WIDTH, REC_HEIGHT, 24 << 16 | 1, 0, REC_BYTES, 0, 0, 0, 0,
        REC_FOURCC('L','I','S','T'), 92, REC_FOURCC('s','t','r','l'),
        REC_FOURCC('s','t','r','h'), 56,
        REC_FOURCC('a','u','d','s'), 0, 0, 0, 0, 4, AUDIO_RATE * 4, 0, 0, REC_PCM * 4,
        UINT32_MAX, 4, 0, 0,
        REC_FOURCC('s','t','r','f'), 16,
        2 << 16 | 1, AUDIO_RATE, AUDIO_RATE * 4, 16 << 16 | 4,
        REC_FOURCC('L','I','S','T'), UINT32_MAX, REC_FOURCC('m','o','v','i')
    };
    uint8_t header[sizeof words];
    for (unsigned i = 0; i < sizeof words / sizeof *words; i++)
        for (int b = 0; b < 4; b++)
            header[i * 4 + b] = (uint8_t)(words[i] >> (8 * b));
    return fwrite(header, 1, sizeof header, pipe) == sizeof header;
}

#undef REC_FOURCC

#ifdef _WIN32
/* Start FFmpeg directly so a GUI build never opens a command prompt. */
static FILE *recording_open_encoder(char *command, HANDLE *process)
{
    SECURITY_ATTRIBUTES inherit = { sizeof inherit, NULL, TRUE };
    HANDLE input, output;
    if (!CreatePipe(&input, &output, &inherit, 0))
        return NULL;
    if (!SetHandleInformation(output, HANDLE_FLAG_INHERIT, 0)) {
        CloseHandle(input);
        CloseHandle(output);
        return NULL;
    }

    int fd = _open_osfhandle((intptr_t)output, _O_BINARY | _O_WRONLY);
    FILE *pipe = fd >= 0 ? _fdopen(fd, "wb") : NULL;
    if (!pipe) {
        if (fd >= 0)
            _close(fd);
        else
            CloseHandle(output);
        CloseHandle(input);
        return NULL;
    }

    HANDLE sink = CreateFileA("NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              &inherit, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    STARTUPINFOA startup = { 0 };
    startup.cb = sizeof startup;
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = input;
    startup.hStdOutput = startup.hStdError = sink;
    PROCESS_INFORMATION child;
    BOOL started = sink != INVALID_HANDLE_VALUE &&
        CreateProcessA(NULL, command, NULL, NULL, TRUE, CREATE_NO_WINDOW,
                       NULL, NULL, &startup, &child);
    if (sink != INVALID_HANDLE_VALUE)
        CloseHandle(sink);
    CloseHandle(input);
    if (!started) {
        fclose(pipe);
        return NULL;
    }
    CloseHandle(child.hThread);
    *process = child.hProcess;
    return pipe;
}
#endif

#else
#include "record_android.inc"
#endif

static int recording_worker(void *unused)
{
    (void)unused;
#ifdef __ANDROID__
    AndroidClip clip = {0};
    int sent = 0, result = -1, at_limit = 0;
    int ready = clip_open(&clip);
    if (ready) {
#else
    char command[512];
#ifdef _WIN32
    const char *encoder = "ffmpeg.exe";
#else
    const char *encoder = "if [ -x ./ffmpeg ]; then encoder=./ffmpeg; else encoder=ffmpeg; fi; exec \"$encoder\"";
#endif
    snprintf(command, sizeof command,
             "%s -hide_banner -loglevel error -nostdin -n -probesize 32 -analyzeduration 0 -f avi -i pipe:0 "
             "-c:v libx264 -preset ultrafast -threads 2 -pix_fmt yuv420p -b:v 1600k "
             "-maxrate 2200k -bufsize 4400k -c:a aac -b:a 112k -movflags +faststart "
             "-fs %d -f mp4 \"%s\"", encoder, REC_TARGET_BYTES, s_record.partial);
#ifdef _WIN32
    HANDLE process = NULL;
    FILE *pipe = recording_open_encoder(command, &process);
#else
    FILE *pipe = popen(command, "w");
#endif
    int sent = 0, result = -1;
    if (pipe && recording_header(pipe)) {
#endif
        for (;;) {
            SDL_LockMutex(s_record.mutex);
            while (!s_record.queued && SDL_AtomicGet(&s_record.state) == RECORD_ACTIVE)
                SDL_CondWait(s_record.changed, s_record.mutex);
            if (!s_record.queued) {
                SDL_UnlockMutex(s_record.mutex);
                break;
            }
            RecordingFrame *frame = &s_record.frames[s_record.head];
            SDL_UnlockMutex(s_record.mutex);
#ifdef __ANDROID__
            int status = clip_frame(&clip, frame);
            if (status < 0) { ready = 0; break; }
            if (status > 0) { at_limit = 1; break; }
#else
            if (!recording_chunk(pipe, "00db", frame->bgr, sizeof frame->bgr) ||
                !recording_chunk(pipe, "01wb", frame->pcm, sizeof frame->pcm))
                break;
#endif
            sent++;
            SDL_LockMutex(s_record.mutex);
            s_record.head = (s_record.head + 1) % REC_QUEUE;
            s_record.queued--;
            SDL_UnlockMutex(s_record.mutex);
        }
    }
#ifdef __ANDROID__
    SDL_LockMutex(s_record.mutex);
    SDL_AtomicSet(&s_record.state, RECORD_FINISHING);
    SDL_UnlockMutex(s_record.mutex);
    result = clip_close(&clip, ready && (sent || at_limit));
    SDL_LockMutex(s_record.mutex);
    int state = result ? RECORD_FAILED : at_limit ? RECORD_LIMIT : s_record.reason;
#else
    if (pipe) {
#ifdef _WIN32
        fclose(pipe);
        DWORD status;
        if (WaitForSingleObject(process, INFINITE) == WAIT_OBJECT_0 &&
            GetExitCodeProcess(process, &status))
            result = status == 0 ? 0 : -1;
        CloseHandle(process);
#else
        result = pclose(pipe);
#endif
    }
    struct stat file;
    int known_size = stat(s_record.partial, &file) == 0;
    int at_limit = known_size && file.st_size >= REC_TARGET_BYTES - 250000;
    SDL_LockMutex(s_record.mutex);
    int state = RECORD_FAILED;
    if (result == 0 && sent && known_size && file.st_size > 0 && file.st_size <= REC_MAX_BYTES &&
        compat_replace(s_record.partial, s_record.file) == 0) {
        state = at_limit ? RECORD_LIMIT : s_record.reason;
        printf("Gameplay recording saved: %s (%lld bytes)\n", s_record.file, (long long)file.st_size);
    } else {
        remove(s_record.partial);
        fprintf(stderr, "Gameplay recording failed. Check FFmpeg and available storage.\n");
    }
#endif
    SDL_AtomicSet(&s_record.state, state);
    SDL_UnlockMutex(s_record.mutex);
    return 0;
}

int video_record_status(void)
{
    return SDL_AtomicGet(&s_record.state);
}

static void recording_stop(int reason)
{
    if (!s_record.thread)
        return;
    SDL_LockMutex(s_record.mutex);
    if (video_record_status() == RECORD_ACTIVE) {
        s_record.reason = reason;
        SDL_AtomicSet(&s_record.state, RECORD_FINISHING);
        SDL_CondSignal(s_record.changed);
    }
    SDL_UnlockMutex(s_record.mutex);
    audio_record_stop();
}

void video_record_stop(void)
{
    recording_stop(RECORD_SAVED);
}

static void recording_release(void)
{
    if (s_record.thread)
        SDL_WaitThread(s_record.thread, NULL);
    if (s_record.changed)
        SDL_DestroyCond(s_record.changed);
    if (s_record.mutex)
        SDL_DestroyMutex(s_record.mutex);
    free(s_record.frames);
    free(s_record.source);
    s_record.thread = NULL;
    s_record.changed = NULL;
    s_record.mutex = NULL;
    s_record.frames = NULL;
    s_record.source = NULL;
}

int video_record_start(void)
{
    int state = video_record_status();
    if (state == RECORD_ACTIVE || state == RECORD_FINISHING)
        return 0;
    recording_release();
#ifdef __ANDROID__
    int h = REC_WIDTH * SCREEN_H / SCREEN_W;
    s_record.height = h >= REC_HEIGHT ? REC_HEIGHT : (h + 15) & ~15;
#else
    if (compat_mkdir("recordings") != 0)
        goto failed;
    snprintf(s_record.file, sizeof s_record.file, "recordings/diablo-ii-%lld-%llu.mp4",
             (long long)time(NULL), (unsigned long long)SDL_GetPerformanceCounter());
    snprintf(s_record.partial, sizeof s_record.partial, "%s.part", s_record.file);
#endif
    s_record.frames = malloc(sizeof *s_record.frames * REC_QUEUE);
#ifdef __ANDROID__
    s_record.source = malloc(sizeof *s_record.source * SCREEN_MAX_W * SCREEN_MAX_H);
#else
    s_record.source = malloc(sizeof *s_record.source * SCREEN_W * SCREEN_H);
#endif
    s_record.mutex = SDL_CreateMutex();
    s_record.changed = SDL_CreateCond();
    if (!s_record.frames || !s_record.source || !s_record.mutex || !s_record.changed)
        goto failed;
#if !defined(_WIN32) && !defined(__ANDROID__)
    /* FFmpeg closes its input at the file limit. Treat that as a pipe write error. */
    signal(SIGPIPE, SIG_IGN);
#endif
    s_record.head = s_record.queued = 0;
    s_record.reason = RECORD_SAVED;
    s_record.next = SDL_GetTicks() + 100; /* Give the audio callback its first buffer. */
    audio_record_start();
    SDL_AtomicSet(&s_record.state, RECORD_ACTIVE);
    s_record.thread = SDL_CreateThread(recording_worker, "gameplay-recording", NULL);
    if (s_record.thread)
        return 1;
failed:
    audio_record_stop();
    recording_release();
    SDL_AtomicSet(&s_record.state, RECORD_FAILED);
    return 0;
}

static int recording_needs_conversion(void);

void video_record_frame(void)
{
    int state = video_record_status();
    if (state != RECORD_ACTIVE) {
        if (s_record.thread && state != RECORD_FINISHING) {
            audio_record_stop();
            recording_release();
        }
        return;
    }
    uint32_t now = SDL_GetTicks();
    if ((int32_t)(now - s_record.next) < 0)
        return;
    const uint32_t frame_ms = 1000 / REC_FPS;
    unsigned due = (now - s_record.next) / frame_ms + 1;
    SDL_LockMutex(s_record.mutex);
    unsigned queued = s_record.queued, tail = (s_record.head + queued) % REC_QUEUE;
    SDL_UnlockMutex(s_record.mutex);
    if (due > REC_QUEUE - queued) {
        recording_stop(RECORD_SLOW);
        return;
    }
    s_record.next += due * frame_ms;
    /* Already-lit indexed frames need only the pixels that reach the recording. */
    int convert=recording_needs_conversion();
    if (convert) video_grab_argb(s_record.source);
    static int from_x[REC_WIDTH], last_w;
    if (last_w!=SCREEN_W) {
        last_w=SCREEN_W;
        for (int i=0;i<REC_WIDTH;i++) from_x[i]=i*SCREEN_W/REC_WIDTH;
    }
    RecordingFrame *frame = &s_record.frames[tail];
    int image_h = REC_WIDTH * SCREEN_H / SCREEN_W;
    int margin = (REC_HEIGHT - image_h) / 2;
    for (int y = 0, n = 0; y < REC_HEIGHT; y++) {
        if (y < margin || y >= margin + image_h) {
            memset(frame->bgr + n, 0, REC_WIDTH * 3);
            n += REC_WIDTH * 3;
            continue;
        }
        int offset = (image_h - 1 - (y - margin)) * SCREEN_H / image_h * SCREEN_W;
        for (int x = 0; x < REC_WIDTH; x++) {
            int pos=offset+from_x[x];
            uint32_t pixel=convert ? s_record.source[pos] : g_fb.pal[g_fb.px[pos]];
            frame->bgr[n++] = (uint8_t)pixel;
            frame->bgr[n++] = (uint8_t)(pixel >> 8);
            frame->bgr[n++] = (uint8_t)(pixel >> 16);
        }
    }
    for (unsigned i = 0; i < due; i++) {
        RecordingFrame *out = &s_record.frames[(tail + i) % REC_QUEUE];
        if (out != frame)
            memcpy(out->bgr, frame->bgr, sizeof out->bgr);
        audio_record_read(out->pcm, REC_PCM);
    }
    SDL_LockMutex(s_record.mutex);
    s_record.queued += due;
    SDL_CondSignal(s_record.changed);
    SDL_UnlockMutex(s_record.mutex);
}

void video_record_shutdown(void)
{
    video_record_stop();
    recording_release();
}

#else
int video_record_status(void) { return RECORD_FAILED; }
int video_record_start(void) { return 0; }
void video_record_stop(void) {}
void video_record_frame(void) {}
void video_record_shutdown(void) {}
#endif
