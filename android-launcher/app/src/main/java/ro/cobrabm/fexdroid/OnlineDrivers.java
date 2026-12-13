package ro.cobrabm.fexdroid;
import android.content.Context;
import android.os.Build;
import org.json.*;
import java.io.*;
import java.net.*;
import java.nio.file.Files;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.*;
final class OnlineDrivers {
    private static final String ROOT="https://github.com/StevenMXZ/Adreno-Tools-Drivers/releases/download/";
    static final class Asset {
        final String name,url,sha; final boolean mali;
        Asset(String name,String url,String sha,boolean mali){this.name=name;this.url=url;this.sha=sha;this.mali=mali;}
    }
    static final Asset PANVK=new Asset("MineGraph PanVK 26.3.0 panvk.8",
        "https://github.com/MineGraph-bilibili/panvk-Android/releases/download/Mesa.26.3.0-panvk.8/Mesa.26.3.0-panvk.8.zip",
        "e71e23cdd2ddf52f72d7c348b5754df323cd56fbe6e0087b4c5c9b116565be4b",true);
    private static HttpURLConnection open(String url) throws IOException {
        for(int i=0;i<8;i++){
            URL u=new URL(url);
            String h=u.getHost().toLowerCase(Locale.ROOT);
            if(!"https".equals(u.getProtocol()) || !(h.equals("github.com")||h.equals("api.github.com")||h.endsWith(".githubusercontent.com")))
                throw new IOException("Untrusted download host");
            HttpURLConnection c=(HttpURLConnection)u.openConnection();
            c.setInstanceFollowRedirects(false);c.setConnectTimeout(20000);c.setReadTimeout(30000);
            c.setRequestProperty("User-Agent","TLOU-Daedalus/0.3.0");
            int status=c.getResponseCode();
            if(status>=300&&status<400){String target=c.getHeaderField("Location");c.disconnect();if(target==null)throw new IOException("Missing redirect");url=new URL(u,target).toString();continue;}
            if(status!=200){c.disconnect();throw new IOException("GitHub HTTP "+status);}
            return c;
        }
        throw new IOException("Too many redirects");
    }
    static List<Asset> turnipAssets() throws Exception {
        String gpu=BuiltinDrivers.renderer().toLowerCase(Locale.ROOT);
        if(!gpu.contains("adreno"))throw new IOException("Turnip requires Adreno");
        HttpURLConnection c=open("https://api.github.com/repos/StevenMXZ/Adreno-Tools-Drivers/releases?per_page=10");
        try(InputStream in=c.getInputStream(); ByteArrayOutputStream out=new ByteArrayOutputStream()){
            byte[] buf=new byte[16384];int n;while((n=in.read(buf))!=-1){if(out.size()+n>4*1024*1024)throw new IOException("Release list too large");out.write(buf,0,n);}
            JSONArray releases=new JSONArray(out.toString("UTF-8"));List<Asset> result=new ArrayList<>();
            for(int i=0;i<releases.length();i++){
                JSONObject release=releases.getJSONObject(i);if(release.optBoolean("draft"))continue;
                JSONArray assets=release.optJSONArray("assets");if(assets==null)continue;
                for(int j=0;j<assets.length();j++){
                    JSONObject a=assets.getJSONObject(j);String name=a.optString("name"),url=a.optString("browser_download_url");
                    if(!name.toLowerCase(Locale.ROOT).endsWith(".zip")||!name.toLowerCase(Locale.ROOT).contains("turnip")||!url.startsWith(ROOT)||a.optLong("size")>256L*1024*1024)continue;
                    String digest=a.optString("digest");String sha=digest.matches("sha256:[0-9a-fA-F]{64}")?digest.substring(7).toLowerCase(Locale.ROOT):"";
                    result.add(new Asset(name+" • "+release.optString("tag_name"),url,sha,false));
                }
            }return result;
        }finally{c.disconnect();}
    }
    static DriverArchive.Installed install(Context ctx, Asset asset) throws Exception {
        if(asset.mali&&!MaliSupport.eligible())throw new IOException("Unsupported Mali device");
        if(!asset.mali&&!BuiltinDrivers.renderer().toLowerCase(Locale.ROOT).contains("adreno"))throw new IOException("Turnip requires Adreno");
        File tmp=File.createTempFile("driver-download-",".zip",ctx.getCacheDir());
        HttpURLConnection c=null;
        try {
            c=open(asset.url);MessageDigest digest=MessageDigest.getInstance("SHA-256");
            try(InputStream in=c.getInputStream();OutputStream out=new FileOutputStream(tmp)){
                byte[] buf=new byte[65536];long total=0;int n;
                while((n=in.read(buf))!=-1){total+=n;if(total>256L*1024*1024)throw new IOException("Driver archive too large");digest.update(buf,0,n);out.write(buf,0,n);}
            }
            StringBuilder sha=new StringBuilder();for(byte v:digest.digest())sha.append(String.format(Locale.ROOT,"%02x",v&255));
            if(!asset.sha.isEmpty()&&!asset.sha.equals(sha.toString()))throw new IOException("Driver SHA-256 mismatch");
            try(InputStream in=new FileInputStream(tmp)){
                return DriverArchive.install(new File(ctx.getFilesDir(),"drivers"),in,Build.VERSION.SDK_INT,meta->{
                    JSONObject j=new JSONObject(new String(Files.readAllBytes(meta.toPath()),StandardCharsets.UTF_8));
                    String lib=j.getString("libraryName");
                    if(asset.mali?!lib.toLowerCase(Locale.ROOT).contains("pan"):!lib.contains("freedreno"))throw new IOException("Wrong GPU driver");
                    return new DriverArchive.Metadata(j.optString("name",asset.name),lib,Math.max(asset.mali?35:21,j.optInt("minApi",26)));
                });
            }
        }finally{if(c!=null)c.disconnect();Files.deleteIfExists(tmp.toPath());}
    }
}