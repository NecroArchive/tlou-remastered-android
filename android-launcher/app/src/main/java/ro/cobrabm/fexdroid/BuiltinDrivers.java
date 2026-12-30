package ro.cobrabm.fexdroid;

import android.content.Context;
import android.content.SharedPreferences;
import android.os.Build;
import android.opengl.EGL14;
import android.opengl.EGLConfig;
import android.opengl.EGLContext;
import android.opengl.EGLDisplay;
import android.opengl.EGLSurface;
import android.opengl.GLES20;
import org.json.JSONObject;
import java.io.File;
import java.io.InputStream;
import java.nio.file.Files;
import java.util.Locale;

/** Install pinned, SHA-256-verified drivers for the detected GPU. */
final class BuiltinDrivers {
    private static final String ASSET="drivers/turnip-v27-r2-a6xx-a7xx.zip";
    private static final String SHA="8d30be022582d0c03b1918c019540491d00439e14e9e5e1359fe0bb19004f781";
    private static final String ASSET_8XX="drivers/turnip-gen8-v39-patched-a8xx.zip";
    private static final String SHA_8XX="bd457b30f195cf93a334b5302c221b1b5cb59c79c485935decf95d560a38c8a2";

    static final String PERFORMANCE_NAME="Turnip Gen 41 Performance";
    static final String PERFORMANCE_SHA="d333493a3d6895da72c3074cc9bf77f033bd4ea176e36c0abffeba9865c97ba8";
    private static final String PERFORMANCE_ASSET="drivers/turnip-gen41-performance.zip";
    static final String MIGRATED="driver_gen41_performance_selected_v1";

    static boolean supportsPerformance(String gpu) {
        return gpu!=null && gpu.matches("(?i).*\\badreno(?:\\s*\\(tm\\))?\\s*[- ]?[78][0-9]{2}\\b.*");
    }

    static String displayName(DriverArchive.Installed driver) {
        return PERFORMANCE_SHA.equals(driver.id)?PERFORMANCE_NAME:driver.name;
    }

    private BuiltinDrivers() {}

    // Query an actual EGL renderer. Build.MODEL and Snapdragon model strings
    // cannot reliably distinguish Adreno 7xx from 8xx; do not guess.
    static String renderer() {
        EGLDisplay display=EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY);
        if(display==EGL14.EGL_NO_DISPLAY)return "";
        int[] version=new int[2];
        if(!EGL14.eglInitialize(display,version,0,version,1))return "";
        EGLContext context=EGL14.EGL_NO_CONTEXT;
        EGLSurface surface=EGL14.EGL_NO_SURFACE;
        try {
            int[] attributes={
                EGL14.EGL_RENDERABLE_TYPE,EGL14.EGL_OPENGL_ES2_BIT,
                EGL14.EGL_SURFACE_TYPE,EGL14.EGL_PBUFFER_BIT,
                EGL14.EGL_RED_SIZE,8,EGL14.EGL_GREEN_SIZE,8,EGL14.EGL_BLUE_SIZE,8,
                EGL14.EGL_NONE
            };
            EGLConfig[] config=new EGLConfig[1];
            int[] count={0};
            if(!EGL14.eglChooseConfig(display,attributes,0,config,0,1,count,0) ||
               count[0]<1)return "";
            context=EGL14.eglCreateContext(display,config[0],EGL14.EGL_NO_CONTEXT,
                new int[]{EGL14.EGL_CONTEXT_CLIENT_VERSION,2,EGL14.EGL_NONE},0);
            if(context==EGL14.EGL_NO_CONTEXT)return "";
            surface=EGL14.eglCreatePbufferSurface(display,config[0],
                new int[]{EGL14.EGL_WIDTH,1,EGL14.EGL_HEIGHT,1,EGL14.EGL_NONE},0);
            if(surface==EGL14.EGL_NO_SURFACE)return "";
            if(!EGL14.eglMakeCurrent(display,surface,surface,context))return "";
            String gpu=GLES20.glGetString(GLES20.GL_RENDERER);
            return gpu==null?"":gpu;
        } finally {
            EGL14.eglMakeCurrent(display,EGL14.EGL_NO_SURFACE,
                EGL14.EGL_NO_SURFACE,EGL14.EGL_NO_CONTEXT);
            if(surface!=EGL14.EGL_NO_SURFACE)EGL14.eglDestroySurface(display,surface);
            if(context!=EGL14.EGL_NO_CONTEXT)EGL14.eglDestroyContext(display,context);
            EGL14.eglTerminate(display);
        }
    }

    static boolean isPreviousBundledDefault(Context context, SharedPreferences p) {
        final String display=p.getString("driver_name","");
        final String oldId;
        if("Turnip Gen8 V38 Patched · Adreno 8xx".equals(display))
            oldId="2bbb279a3da7680503a54a51a3051c7a4302c8fb2a089f8b183b4b5d6ba9ac17";
        else if("Turnip v27.0.0-R1 · Adreno 6xx/7xx".equals(display))
            oldId="07938ef843a73dd47ebb88ba9c2d3bca011667bd2b657e3b4a75d9ba8ed591a0";
        else return false;
        File expected=new File(new File(new File(context.getFilesDir(),"drivers"),oldId),
                               "libvulkan_freedreno.so");
        return expected.getAbsolutePath().equals(p.getString("driver_path",""));
    }

    static final String BACHATA_SHA="68d4eccc1442cb0bef08228c90127388e68bf6087898abc492c717b9a06ca61f";
    static final String BACHATA_NAME="PanVK 3.2 (Bachata)";
    private static final String BACHATA_LIB="9002ddaf65a16b3a4b404a5004ac6952a075879809415bd01aa0ec93d118b971";
    private static final String MINEGRAPH_LIB="e894207420d5a166a7c56bccc10dd8361a557c62d7b4216d00757e3749d61aea";

    static synchronized void selectBachata(Context context) throws Exception {
        if (!MaliSupport.eligible()) throw new java.io.IOException("Unsupported Mali device");
        activatePanvk(context,true,true);
    }

    static synchronized void ensurePanvk(Context context, boolean force) throws Exception {
        String selected=PortSettings.prefs(context).getString("driver_path","");
        File root=new File(context.getFilesDir(),"drivers");
        boolean bachata=!force && MaliSupport.bundled(root,selected,BACHATA_SHA);
        // Preserve imported selections, including a missing driver which the
        // launcher will report. A missing bundled file is repaired in place.
        if(!force && !selected.isEmpty() && !bachata &&
                !MaliSupport.bundled(root,selected,OnlineDrivers.PANVK.sha))return;
        activatePanvk(context,bachata,force);
    }

    private static void activatePanvk(Context context,boolean bachata,boolean force) throws Exception {
        SharedPreferences p=PortSettings.prefs(context);
        String selected=p.getString("driver_path","");
        File root=new File(context.getFilesDir(),"drivers");
        String sha=bachata?BACHATA_SHA:OnlineDrivers.PANVK.sha;
        String librarySha=bachata?BACHATA_LIB:MINEGRAPH_LIB;
        String name=bachata?BACHATA_NAME:OnlineDrivers.PANVK.name;
        DriverArchive.Installed installed;
        try {
            installed=DriverArchive.read(root,sha,Build.VERSION.SDK_INT);
            DriverArchive.validateLibrary(installed.library);
            if(!MaliSupport.bundled(root,installed.library.getAbsolutePath(),sha) ||
                    !MaliSupport.matchesLibrary(installed.library,librarySha))
                throw new java.io.IOException("Invalid cached PanVK library");
        } catch(java.io.IOException missing) {
            try(InputStream in=context.getAssets().open(bachata?"drivers/bachata.zip":"drivers/panvk.zip")) {
                installed=DriverArchive.install(root,in,Build.VERSION.SDK_INT,
                    file->new DriverArchive.Metadata(name,"libvulkan_panfrost.so",35),sha);
            }
            if(!MaliSupport.bundled(root,installed.library.getAbsolutePath(),sha) ||
                    !MaliSupport.matchesLibrary(installed.library,librarySha))
                throw new java.io.IOException("Bundled PanVK library digest mismatch");
        }
        if(!force && installed.library.getAbsolutePath().equals(selected) &&
                name.equals(p.getString("driver_name","")))return;
        if(force || selected.equals(p.getString("driver_path",""))) {
            p.edit().putString("driver_path",installed.library.getAbsolutePath())
                .putString("driver_name",name).apply();
        }
    }

    static synchronized void ensureDefault(Context context) throws Exception {
        SharedPreferences p=PortSettings.prefs(context);
        final String gpu;
        try { gpu=renderer(); }
        catch(Throwable e) { return; } // unknown GPU: keep system default
        if(MaliSupport.eligible(gpu)) { ensurePanvk(context,false); return; }
        String name=gpu.toLowerCase(Locale.ROOT);
        if(!name.contains("adreno"))return;
        boolean a8=name.matches(".*\\b8[0-9]{2}\\b.*");
        boolean a67=name.matches(".*\\b[67][0-9]{2}\\b.*");
        if(!a8 && !a67)return;
        boolean performance=false;
        if(supportsPerformance(gpu)) {
            try(InputStream check=context.getAssets().open(PERFORMANCE_ASSET)) {
                performance=check.read()!=-1;
            } catch(java.io.FileNotFoundException absent) {
                android.util.Log.w("TLOU","No Gen 41 asset in this developer build");
            }
        }
        String asset=performance?PERFORMANCE_ASSET:a8?ASSET_8XX:ASSET;
        String digest=performance?PERFORMANCE_SHA:a8?SHA_8XX:SHA;
        String display=performance?PERFORMANCE_NAME:a8?"Turnip Gen8 V39 Patched · Adreno 8xx":"Turnip v27.0.0-R2 · Adreno 6xx/7xx";
        File drivers=new File(context.getFilesDir(),"drivers");
        try {
            DriverArchive.Installed installed;
            File destination=new File(drivers,digest);
            if(destination.isDirectory()) {
                installed=DriverArchive.read(drivers,digest,Build.VERSION.SDK_INT);
                DriverArchive.validateLibrary(installed.library);
            } else {
                try(InputStream archive=context.getAssets().open(asset)){
                    installed=DriverArchive.install(drivers,archive,Build.VERSION.SDK_INT,file->{
                        JSONObject meta=new JSONObject(new String(Files.readAllBytes(file.toPath()),
                            java.nio.charset.StandardCharsets.UTF_8));
                        return new DriverArchive.Metadata(
                            meta.optString("name",display),
                            meta.optString("libraryName","libvulkan_freedreno.so"),
                            meta.optInt("minApi",26));
                    });
                }
            }
            if(!digest.equals(installed.id))
                throw new IllegalStateException("Bundled Turnip archive digest mismatch");
            // Apply the new release default once on upgrades as well as fresh installs.
            // Re-read here so a user choice made during extraction wins.
            if(performance && !p.getBoolean(MIGRATED,false)) {
                p.edit().putString("driver_path",installed.library.getAbsolutePath())
                    .putString("driver_name",display).putBoolean(MIGRATED,true).apply();
            } else if(!p.contains("driver_path") || isPreviousBundledDefault(context,p)) {
                p.edit().putString("driver_path",installed.library.getAbsolutePath())
                    .putString("driver_name",display).apply();
            }
        } catch(java.io.FileNotFoundException missingAsset) {
            // Developer checkout without staged APK assets: system driver, never
            // secretly pick an incompatible one.
        }
    }
}
