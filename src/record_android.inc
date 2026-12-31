/* Worker thread only. Android supplies AVC/AAC and MediaStore instead of ffmpeg. */
#include <jni.h>
typedef struct {
    JNIEnv *env;
    jobject encoder;
    jmethodID write, finish;
    jbyteArray picture, audio;
    uint8_t *yuv;
    int bytes;
} AndroidClip;

static int clip_error(JNIEnv *e)
{
    if (!(*e)->ExceptionCheck(e)) return 0;
    (*e)->ExceptionDescribe(e);
    (*e)->ExceptionClear(e);
    return 1;
}

static int clip_open(AndroidClip *c)
{
    JNIEnv *e = SDL_AndroidGetJNIEnv();
    if (!e || (*e)->PushLocalFrame(e, 16) < 0) return 0;
    c->env = e;
    jobject activity = SDL_AndroidGetActivity();
    if (clip_error(e) || !activity) return 0;
    jclass cls = (*e)->GetObjectClass(e, activity);
    jmethodID get = (*e)->GetMethodID(e, cls, "getApplication", "()Landroid/app/Application;");
    if (clip_error(e) || !get) return 0;
    jobject app = (*e)->CallObjectMethod(e, activity, get);
    if (clip_error(e) || !app) return 0;
    cls = (*e)->GetObjectClass(e, app);
    jmethodID make = (*e)->GetMethodID(e, cls, "newRecorder", "()Ljava/lang/Object;");
    if (clip_error(e) || !make) return 0;
    c->encoder = (*e)->CallObjectMethod(e, app, make);
    if (clip_error(e) || !c->encoder) return 0;
    cls = (*e)->GetObjectClass(e, c->encoder);
    c->finish = (*e)->GetMethodID(e, cls, "finish", "(Z)Z");
    if (clip_error(e) || !c->finish) return 0;
    c->write = (*e)->GetMethodID(e, cls, "write", "([B[B)I");
    if (clip_error(e) || !c->write) return 0;
    jmethodID open = (*e)->GetMethodID(e, cls, "open", "(IIIIII)V");
    if (clip_error(e) || !open) return 0;
    c->bytes = REC_WIDTH * s_record.height * 3 / 2;
    c->yuv = malloc(c->bytes);
    if (!c->yuv) return 0;
    c->picture = (*e)->NewByteArray(e, c->bytes);
    if (clip_error(e) || !c->picture) return 0;
    c->audio = (*e)->NewByteArray(e, REC_PCM * 4);
    if (clip_error(e) || !c->audio) return 0;
    (*e)->CallVoidMethod(e,c->encoder,open,REC_WIDTH,s_record.height,REC_FPS,AUDIO_RATE,REC_TARGET_BYTES,REC_MAX_BYTES);
    return !clip_error(e);
}

/* Bottom-up BGR to limited-range BT.601 I420. Average chroma across each 2x2 block. */
static int clip_frame(AndroidClip *c, const RecordingFrame *frame)
{
    int h = s_record.height, w = REC_WIDTH;
    uint8_t *u = c->yuv + w*h, *v = u + w*h/4;
    for (int y=0;y<h;y+=2) {
        const uint8_t *row = frame->bgr + ((REC_HEIGHT+h)/2-1-y)*w*3;
        for (int x=0;x<w;x+=2) {
            int r=0,g=0,b=0;
            for (int j=0;j<2;j++) for (int i=0;i<2;i++) {
                const uint8_t *p = row + (x+i-j*w)*3;
                c->yuv[(y+j)*w+x+i] = 16 + ((66*p[2]+129*p[1]+25*p[0]+128)>>8);
                r+=p[2]; g+=p[1]; b+=p[0];
            }
            *u++ = 128 + ((-38*r-74*g+112*b+512)>>10);
            *v++ = 128 + ((112*r-94*g-18*b+512)>>10);
        }
    }
    JNIEnv *e = c->env;
    (*e)->SetByteArrayRegion(e,c->picture,0,c->bytes,(const jbyte *)c->yuv);
    (*e)->SetByteArrayRegion(e,c->audio,0,REC_PCM*4,(const jbyte *)frame->pcm);
    if (clip_error(e)) return -1;
    int result = (*e)->CallIntMethod(e,c->encoder,c->write,c->picture,c->audio);
    return clip_error(e) ? -1 : result;
}

static int clip_close(AndroidClip *c, int save)
{
    JNIEnv *e = c->env;
    free(c->yuv);
    if (!e) return -1;
    int ok = c->finish && (*e)->CallBooleanMethod(e,c->encoder,c->finish,(jboolean)save);
    if (clip_error(e)) ok = 0;
    (*e)->PopLocalFrame(e,NULL);
    return ok ? 0 : -1;
}
