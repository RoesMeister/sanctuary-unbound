package io.github.roesmeister.sanctuaryunbound.experimental;

import android.app.Activity;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.util.zip.*;

public final class Setup extends Activity {
    private TextView status;
    private Button choose;
    private File data;

    private static final String REPO="RoesMeister/sanctuary-unbound";
    private static final String PREFIX="Sanctuary-Unbound-Android-ARM64-experimental-";
    private boolean resolved;

    private void checkUpdate() {
        // Never hold startup for a slow or offline connection.
        getWindow().getDecorView().postDelayed(() -> offer(0,null),1500);
        new Thread(() -> {
            java.net.HttpURLConnection c=null;
            int best=0;
            String address=null;
            try {
                int installed=getPackageManager().getPackageInfo(getPackageName(),0).versionCode;
                c=(java.net.HttpURLConnection)new java.net.URL("https://api.github.com/repos/"+REPO+"/releases/latest").openConnection();
                c.setConnectTimeout(1200);
                c.setReadTimeout(1200);
                c.setInstanceFollowRedirects(false);
                c.setRequestProperty("User-Agent","Sanctuary-Unbound-Android/"+installed);
                if(c.getResponseCode()!=200)throw new IOException();
                ByteArrayOutputStream bytes=new ByteArrayOutputStream();
                try(InputStream input=c.getInputStream()){
                    byte[] buf=new byte[8192];
                    for(int n;(n=input.read(buf))!=-1;){
                        if(bytes.size()+n>524288)throw new IOException();
                        bytes.write(buf,0,n);
                    }
                }
                org.json.JSONObject release=new org.json.JSONObject(bytes.toString("UTF-8"));
                String tag=release.getString("tag_name");
                if(!tag.matches("[a-zA-Z0-9._-]+"))throw new IOException();
                org.json.JSONArray assets=release.getJSONArray("assets");
                for(int i=0;i<assets.length();i++){
                    org.json.JSONObject a=assets.getJSONObject(i);
                    String name=a.getString("name");
                    if(!name.matches(PREFIX+"[1-9][0-9]{0,8}[.]apk"))continue;
                    int code=Integer.parseInt(name.substring(PREFIX.length(),name.length()-4));
                    String url="https://github.com/"+REPO+"/releases/download/"+tag+"/"+name;
                    if(code>installed && code>best && url.equals(a.getString("browser_download_url"))){
                        best=code;
                        address=url;
                    }
                }
            } catch(Exception ignored) { /* Offline play is supported. */ }
            finally { if(c!=null)c.disconnect(); }
            final int version=best;
            final String link=address;
            runOnUiThread(() -> offer(version,link));
        },"UpdateCheck").start();
    }

    private void offer(int code,String link) {
        if(resolved || isFinishing() || isDestroyed())return;
        resolved=true;
        if(link==null){play();return;}
        new android.app.AlertDialog.Builder(this)
            .setTitle("Sanctuary Unbound - Android "+code)
            .setMessage(R.string.update_apk)
            .setPositiveButton(android.R.string.ok,(dialog,which)->{
                try {
                    if(android.os.Build.VERSION.SDK_INT<29)throw new UnsupportedOperationException();
                    android.app.DownloadManager dm=getSystemService(android.app.DownloadManager.class);
                    dm.enqueue(new android.app.DownloadManager.Request(Uri.parse(link))
                        .setDestinationInExternalPublicDir(android.os.Environment.DIRECTORY_DOWNLOADS,PREFIX+code+".apk")
                        .setNotificationVisibility(android.app.DownloadManager.Request.VISIBILITY_VISIBLE_NOTIFY_COMPLETED)
                        .setMimeType("application/vnd.android.package-archive"));
                    finish();
                } catch(RuntimeException e) {
                    try {startActivity(new Intent(Intent.ACTION_VIEW,Uri.parse(link)));finish();}
                    catch(RuntimeException unavailable){play();}
                }
            })
            .setNegativeButton(android.R.string.cancel,(dialog,which)->play())
            .setOnCancelListener(dialog->play()).show();
    }

    private void play() {
        startActivity(new Intent(this, org.libsdl.app.SDLActivity.class));
        finish();
    }
    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        data = new File(getFilesDir(), "data.zip");
        if (data.isFile()) { checkUpdate(); return; }
        LinearLayout panel = new LinearLayout(this);
        panel.setBackgroundColor(0xff210e18);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setGravity(Gravity.CENTER);
        TextView title = new TextView(this);
        title.setText("DII: Sanctuary Unbound");
        title.setTextColor(0xffffd583);
        title.setTextSize(27);
        panel.addView(title);
        status = new TextView(this);
        status.setText(R.string.instructions);
        status.setGravity(Gravity.CENTER);
        status.setPadding(40,22,40,22);
        panel.addView(status);
        choose = new Button(this);
        choose.setText("data.zip");
        choose.setOnClickListener(v -> startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT)
            .addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"),1));
        panel.addView(choose);
        setContentView(panel);
    }
    @Override protected void onActivityResult(int request,int result,Intent intent) {
        super.onActivityResult(request,result,intent);
        if(request!=1 || result!=RESULT_OK || intent==null || intent.getData()==null)return;
        Uri uri=intent.getData();
        choose.setEnabled(false);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        new Thread(() -> copy(uri),"Import").start();
    }
    private void copy(Uri uri) {
        File tmp = new File(getFilesDir(),"data.part");
        try {
            try(InputStream in=getContentResolver().openInputStream(uri);
                FileOutputStream out=new FileOutputStream(tmp)){
                if (in==null) throw new IOException();
                byte[] buf=new byte[512*1024];
                long total=0, next=0;
                for(int n;(n=in.read(buf))!=-1;){
                    out.write(buf,0,n);
                    total+=n;
                    if(total>=next){
                        String line="data.zip    "+(total>>20)+" MiB …";
                        runOnUiThread(() -> status.setText(line));
                        next=total+8*1024*1024;
                    }
                }
                out.getFD().sync();
            }
            boolean global=false, local=false;
            try(ZipFile zip=new ZipFile(tmp)){
                java.util.Enumeration<? extends ZipEntry> list=zip.entries();
                while(list.hasMoreElements()){
                    ZipEntry e=list.nextElement();
                    if(e.isDirectory())continue;
                    String path=e.getName().toLowerCase(java.util.Locale.ROOT).replace('\\','/');
                    if(!path.startsWith("data/"))continue;
                    if(e.getMethod()!=ZipEntry.STORED)throw new IOException();
                    global|=path.startsWith("data/global/");
                    local|=path.startsWith("data/local/");
                }
            }
            if(!global || !local || !tmp.renameTo(data))throw new IOException();
            runOnUiThread(() -> { if(!isFinishing() && !isDestroyed())play(); });
        } catch(IOException | RuntimeException e){
            tmp.delete();
            runOnUiThread(() -> {
                getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                status.setText(R.string.failed);
                choose.setEnabled(true);
            });
        }
    }
}