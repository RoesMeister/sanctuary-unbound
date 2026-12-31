package io.github.roesmeister.sanctuaryunbound.experimental;

import java.io.*;
import java.util.*;
import java.util.regex.Pattern;
import java.util.zip.*;

/** Optional loose WK layers only. Never unpack directly into the active character. */
final class WarlockImport {
    private static final String PREFIX = "data/global/chars/wk/";
    private static final Pattern NAME = Pattern.compile(
        "cof/wk[a-z0-9]{5}\\.cof|(hd|tr|lg|ra|la|rh|lh|sh|s[123])/wk\\1[a-z0-9]{8}\\.dcc");
    private static final long LIMIT = 256L << 20;
    private static void require(boolean ok) throws IOException {
        if (!ok) throw new IOException("Invalid or incomplete Warlock pack");
    }
    private static void clear(File dir) throws IOException {
        if (!dir.exists()) return;
        if (dir.isDirectory()) {
            File[] files = dir.listFiles();
            if (files == null) throw new IOException();
            for (File f : files) clear(f);
        }
        require(dir.delete());
    }
    static int installedCount(File root) {
        File active = new File(root, PREFIX);
        if (!new File(active, "cof/wkrnhth.cof").isFile() ||
            !new File(active, "tr/wktrlitrnhth.dcc").isFile()) return 0;
        int count = 0;
        for (String part : "cof hd tr lg ra la rh lh sh s1 s2 s3".split(" ")) {
            String[] files = new File(active, part).list();
            if (files != null) for (String name : files)
                if (NAME.matcher(part + "/" + name).matches()) count++;
        }
        return count;
    }
    static synchronized void recover(File root) throws IOException {
        File active = new File(root, PREFIX);
        File old = new File(root, "wk-import.previous");
        if (old.exists() && !active.exists()) require(old.renameTo(active));
    }
    static synchronized int install(File root, InputStream input) throws IOException {
        return process(root, input, false);
    }
    static synchronized boolean detected(File root, File candidate) {
        if (!candidate.isFile() || candidate.length() <= 0 || candidate.length() > LIMIT ||
            installedCount(root) > 0) return false;
        try (ZipFile data = new ZipFile(new File(root, "data.zip"))) {
            Enumeration<? extends ZipEntry> entries = data.entries();
            while (entries.hasMoreElements()) {
                String path = entries.nextElement().getName().replace('\\','/').toLowerCase(Locale.ROOT);
                if (path.equals("data/classic-lod.flag") || path.equals(PREFIX + "cof/wkrnhth.cof"))
                    return false;
            }
        } catch (IOException e) { return false; }
        try (InputStream in = new FileInputStream(candidate)) {
            return process(root, in, true) > 0;
        } catch (IOException | RuntimeException e) { return false; }
    }
    private static int process(File root, InputStream input, boolean checkOnly) throws IOException {
        recover(root);
        File active = new File(root, PREFIX);
        File old = new File(root, "wk-import.previous");
        File stage = new File(root, "wk-import.staging");
        File archive = new File(root, "wk-import.part");
        clear(stage);
        clear(old);
        require(input != null && stage.mkdir());
        byte[] buf = new byte[65536];
        try {
            try (OutputStream out = new FileOutputStream(archive)) {
                long n = 0;
                for (int k; (k = input.read(buf)) != -1;) {
                    require((n += k) <= LIMIT);
                    out.write(buf, 0, k);
                }
            }
            Set<String> names = new HashSet<>();
            try (ZipFile zip = new ZipFile(archive)) {
                require(zip.size() <= 16000);
                long total = 0;
                Enumeration<? extends ZipEntry> entries = zip.entries();
                while (entries.hasMoreElements()) {
                    ZipEntry e = entries.nextElement();
                    if (e.isDirectory()) continue;
                    String path = e.getName().replace('\\','/').toLowerCase(Locale.ROOT);
                    require(!path.startsWith("/") && !path.contains("../"));
                    int start = path.indexOf(PREFIX);
                    if (start >= 0 && (start == 0 || path.charAt(start-1) == '/'))
                        path = path.substring(start + PREFIX.length());
                    else if (path.startsWith("wk/")) path = path.substring(3);
                    else if (!NAME.matcher(path).matches()) continue;
                    if (!path.endsWith(".dcc") && !path.endsWith(".cof")) continue;
                    require(NAME.matcher(path).matches() && names.add(path));
                    File target = new File(stage, path);
                    File parent = target.getParentFile();
                    if (!checkOnly) require(parent.isDirectory() || parent.mkdir());
                    CRC32 crc = new CRC32();
                    int size = 0;
                    byte[] header = new byte[7];
                    try (InputStream in = zip.getInputStream(e);
                         OutputStream out = checkOnly ? null : new FileOutputStream(target)) {
                        for (int k; (k = in.read(buf)) != -1;) {
                            if (size < 7) System.arraycopy(buf,0,header,size,Math.min(k,7-size));
                            size += k;
                            require(size <= (4 << 20) && (total += k) <= LIMIT);
                            crc.update(buf,0,k);
                            if (!checkOnly) out.write(buf,0,k);
                        }
                    }
                    require(size == e.getSize() && crc.getValue() == e.getCrc() && header[2] == 16);
                    if (path.endsWith(".dcc")) {
                        require(size > 79 && header[0] == 116 && header[1] == 6 &&
                            header[3] > 0 && header[4] == 0 && header[5] == 0 && header[6] == 0);
                    } else {
                        int layers = header[0], frames = header[1];
                        require(layers > 0 && layers <= 16 && frames > 0 &&
                            size >= 28 + layers * 9 + frames * (1 + layers * 16));
                    }
                }
            }
            Set<String> weapons = new HashSet<>();
            for (String name : names) {
                if (!name.endsWith(".dcc")) continue;
                String action = name.substring(10,15);
                require(names.contains("cof/wk" + action + ".cof"));
                if (name.startsWith("rh/") || name.startsWith("lh/")) weapons.add(action);
            }
            for (String mode : "nu tn tw wl rn a1 gh sc".split(" "))
                for (String weapon : "hth 1hs 1ht 2hs 2ht stf bow xbw".split(" "))
                    require(names.contains("cof/wk" + mode + weapon + ".cof"));
            require(names.contains("cof/wkdthth.cof") && names.contains("cof/wkddhth.cof"));
            for (String name : names) {
                if (!name.endsWith(".cof")) continue;
                String action = name.substring(6,11);
                require(action.endsWith("hth") || weapons.contains(action));
                require(names.contains("tr/wktrlit" + action + ".dcc"));
                if (action.startsWith("dt") || action.startsWith("dd")) continue;
                for (String part : new String[]{"hd","lg","ra","la"})
                    require(names.contains(part + "/wk" + part + "lit" + action + ".dcc"));
            }
            if (checkOnly) return names.size();
            File parent = active.getParentFile();
            require(parent.isDirectory() || parent.mkdirs());
            if (active.exists()) require(active.isDirectory() && active.renameTo(old));
            if (!stage.renameTo(active)) {
                recover(root);
                throw new IOException("Could not activate sprites");
            }
            try { clear(old); } catch (IOException ignored) { /* Retry on next import. */ }
            return names.size();
        } finally {
            archive.delete();
            if (stage.exists()) clear(stage);
        }
    }
}
