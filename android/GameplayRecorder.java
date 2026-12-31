package io.github.roesmeister.sanctuaryunbound.experimental;

import android.content.ContentResolver;
import android.content.ContentValues;
import android.content.Context;
import android.media.Image;
import android.media.MediaCodec;
import android.media.MediaCodecInfo;
import android.media.MediaFormat;
import android.media.MediaMuxer;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.os.SystemClock;
import android.provider.MediaStore;
import android.util.Log;
import java.io.*;
import java.nio.ByteBuffer;
import java.util.ArrayList;

/** One instance per clip, driven entirely by the native recording worker. */
public final class GameplayRecorder {
    private static final String TAG = "GameplayRecorder";
    private final Context app;
    private File temp;
    private MediaMuxer mux;
    private int width, height, fps, rate, target, max;
    private long frames, samples, bytes;
    private boolean started;
    private static final class Stream {
        MediaCodec codec;
        int track = -1;
        final MediaCodec.BufferInfo info = new MediaCodec.BufferInfo();
        boolean ended, written;
    }
    private final Stream video = new Stream(), audio = new Stream();
    private final ArrayList<Sample> pending = new ArrayList<>();

    GameplayRecorder(Context app) { this.app = app; }

    private static void start(Stream stream, MediaFormat format) throws IOException {
        stream.codec = MediaCodec.createEncoderByType(format.getString(MediaFormat.KEY_MIME));
        stream.codec.configure(format, null, null, MediaCodec.CONFIGURE_FLAG_ENCODE);
        stream.codec.start();
    }

    public void open(int w, int h, int fps, int rate, int target, int max) throws IOException {
        width = w;
        height = h;
        this.fps = fps;
        this.rate = rate;
        this.target = target;
        this.max = max;
        temp = File.createTempFile("clip-", ".mp4", app.getCacheDir());
        mux = new MediaMuxer(temp.getPath(), MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4);
        MediaFormat v = MediaFormat.createVideoFormat("video/avc", w, h);
        v.setInteger(MediaFormat.KEY_COLOR_FORMAT, MediaCodecInfo.CodecCapabilities.COLOR_FormatYUV420Flexible);
        v.setInteger(MediaFormat.KEY_BIT_RATE, 1600000);
        v.setInteger(MediaFormat.KEY_FRAME_RATE, fps);
        v.setInteger(MediaFormat.KEY_I_FRAME_INTERVAL, 1);
        start(video, v);
        MediaFormat a = MediaFormat.createAudioFormat("audio/mp4a-latm", rate, 2);
        a.setInteger(MediaFormat.KEY_AAC_PROFILE, MediaCodecInfo.CodecProfileLevel.AACObjectLC);
        a.setInteger(MediaFormat.KEY_BIT_RATE, 112000);
        start(audio, a);
    }

    // Some encoders produce several packets before the other track is ready.
    private static final class Sample {
        final Stream stream;
        final ByteBuffer data;
        final MediaCodec.BufferInfo info = new MediaCodec.BufferInfo();
        Sample(Stream stream, ByteBuffer buffer) {
            this.stream = stream;
            MediaCodec.BufferInfo src = stream.info;
            info.set(0, src.size, src.presentationTimeUs, src.flags);
            data = ByteBuffer.allocateDirect(src.size);
            buffer.position(src.offset);
            buffer.limit(src.offset + src.size);
            data.put(buffer).flip();
        }
    }

    private void drain(Stream s, long waitUs) throws IOException {
        while (!s.ended) {
            MediaCodec.BufferInfo info = s.info;
            int id = s.codec.dequeueOutputBuffer(info, waitUs);
            waitUs = 0;
            if (id == MediaCodec.INFO_TRY_AGAIN_LATER) return;
            if (id == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) {
                if (s.track >= 0) throw new IOException("Unexpected codec format change");
                s.track = mux.addTrack(s.codec.getOutputFormat());
                if (video.track >= 0 && audio.track >= 0) {
                    mux.start();
                    started = true;
                    for (Sample sample : pending)
                        mux.writeSampleData(sample.stream.track, sample.data, sample.info);
                    pending.clear();
                }
            } else if (id >= 0) {
                try {
                    if (info.size > 0 && (info.flags & MediaCodec.BUFFER_FLAG_CODEC_CONFIG) == 0) {
                        ByteBuffer data = s.codec.getOutputBuffer(id);
                        bytes += info.size;
                        if (started) mux.writeSampleData(s.track, data, info);
                        else if (bytes <= 2097152 && pending.size() < 256) pending.add(new Sample(s, data));
                        else throw new IOException("Missing encoder track");
                        s.written = true;
                    }
                    s.ended = (info.flags & MediaCodec.BUFFER_FLAG_END_OF_STREAM) != 0;
                } finally {
                    s.codec.releaseOutputBuffer(id, false);
                }
            }
        }
    }

    private int input(Stream stream) throws IOException {
        long deadline = SystemClock.elapsedRealtime() + 3000;
        do {
            drain(stream, 0);
            int id = stream.codec.dequeueInputBuffer(5000);
            if (id >= 0) return id;
        } while (SystemClock.elapsedRealtime() < deadline);
        throw new IOException("Encoder input timed out");
    }

    static void copyPlane(ByteBuffer out, int stride, int step, byte[] src, int offset, int w, int h) {
        int base = out.position();
        for (int y = 0; y < h; y++) {
            int row = base + y * stride;
            if (step == 1) {
                out.position(row);
                out.put(src, offset, w);
            } else {
                for (int x = 0; x < w; x++) out.put(row + x * step, src[offset + x]);
            }
            offset += w;
        }
    }

    public int write(byte[] i420, byte[] pcm) throws IOException {
        int id = input(video);
        Image image = video.codec.getInputImage(id);
        if (image == null) throw new IOException("No writable YUV image");
        Image.Plane[] planes = image.getPlanes();
        int offset = 0;
        for (int i = 0; i < 3; i++) {
            int w = i == 0 ? width : width / 2, h = i == 0 ? height : height / 2;
            Image.Plane p = planes[i];
            copyPlane(p.getBuffer(), p.getRowStride(), p.getPixelStride(), i420, offset, w, h);
            offset += w * h;
        }
        video.codec.queueInputBuffer(id, 0, offset, frames * 1000000L / fps, 0);
        frames++;
        for (int pos = 0; pos < pcm.length;) {
            id = input(audio);
            ByteBuffer data = audio.codec.getInputBuffer(id);
            data.clear();
            int count = Math.min(data.remaining(), pcm.length - pos) & ~3;
            if (count == 0) throw new IOException("Invalid PCM buffer");
            data.put(pcm, pos, count);
            audio.codec.queueInputBuffer(id, 0, count, samples * 1000000L / rate, 0);
            samples += count / 4;
            pos += count;
        }
        drain(video, 0);
        drain(audio, 0);
        return bytes >= target ? 1 : 0;
    }

    private void publish() throws IOException {
        String name = "Sanctuary-Unbound-" + System.currentTimeMillis() + ".mp4";
        if (Build.VERSION.SDK_INT < 29) {
            File movies = app.getExternalFilesDir(Environment.DIRECTORY_MOVIES);
            if (movies == null) throw new IOException("No Movies folder");
            File dir = new File(movies, "Sanctuary Unbound");
            if (!dir.mkdirs() && !dir.isDirectory()) throw new IOException("Cannot create Movies folder");
            File file = new File(dir, name);
            try {
                copy(new FileOutputStream(file));
            } catch (IOException e) {
                file.delete();
                throw e;
            }
            return;
        }
        ContentResolver resolver = app.getContentResolver();
        ContentValues values = new ContentValues();
        values.put(MediaStore.Video.Media.DISPLAY_NAME, name);
        values.put(MediaStore.Video.Media.MIME_TYPE, "video/mp4");
        values.put(MediaStore.Video.Media.RELATIVE_PATH, Environment.DIRECTORY_MOVIES + "/Sanctuary Unbound/");
        values.put(MediaStore.Video.Media.IS_PENDING, 1);
        Uri uri = resolver.insert(MediaStore.Video.Media.EXTERNAL_CONTENT_URI, values);
        if (uri == null) throw new IOException("Cannot create video");
        boolean published = false;
        try {
            copy(resolver.openOutputStream(uri));
            values.clear();
            values.put(MediaStore.Video.Media.IS_PENDING, 0);
            if (resolver.update(uri, values, null, null) != 1) throw new IOException("Cannot publish video");
            published = true;
        } finally {
            if (!published) resolver.delete(uri, null, null);
        }
    }

    private void copy(OutputStream dest) throws IOException {
        if (dest == null) throw new IOException("No video output");
        try (OutputStream out = dest; InputStream in = new FileInputStream(temp)) {
            byte[] buf = new byte[65536];
            int n;
            while ((n = in.read(buf)) != -1) out.write(buf, 0, n);
        }
    }

    public boolean finish(boolean save) {
        try {
            if (!save) return false;
            video.codec.queueInputBuffer(input(video), 0, 0, frames * 1000000L / fps, MediaCodec.BUFFER_FLAG_END_OF_STREAM);
            audio.codec.queueInputBuffer(input(audio), 0, 0, samples * 1000000L / rate, MediaCodec.BUFFER_FLAG_END_OF_STREAM);
            long deadline = SystemClock.elapsedRealtime() + 5000;
            while (!video.ended || !audio.ended) {
                drain(video, 5000);
                drain(audio, 5000);
                if (SystemClock.elapsedRealtime() > deadline) throw new IOException("Encoder flush timed out");
            }
            if (!started || !video.written || !audio.written) throw new IOException("Missing media samples");
            mux.stop();
            if (temp.length() == 0 || temp.length() > max) throw new IOException("Invalid MP4 size");
            publish();
            return true;
        } catch (Exception e) {
            Log.e(TAG, "Cannot finish clip", e);
            return false;
        } finally {
            for (Stream s : new Stream[]{video, audio}) {
                try { if (s.codec != null) s.codec.release(); }
                catch (RuntimeException e) { Log.w(TAG, "Codec cleanup", e); }
            }
            try { if (mux != null) mux.release(); }
            catch (RuntimeException e) { Log.w(TAG, "Muxer cleanup", e); }
            if (temp != null) temp.delete();
        }
    }
}
