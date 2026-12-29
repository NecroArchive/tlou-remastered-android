package ro.cobrabm.fexdroid;
import android.os.Build;
import java.io.File;
import java.util.Locale;
import java.util.Map;
final class MaliSupport {
    static boolean supported(int api,String hardware,String manufacturer,boolean kgsl,boolean mali,String renderer) {
        String h=hardware==null?"":hardware.toLowerCase(Locale.ROOT),s=manufacturer==null?"":manufacturer.toLowerCase(Locale.ROOT);
        return api>=35&&mali&&!kgsl&&!h.contains("exynos")&&!h.startsWith("s5e")&&!s.contains("samsung")&&!h.equals("qcom")&&!s.contains("qualcomm")&&!s.equals("qti")&&renderer!=null&&renderer.matches("(?i).*\\b(?:Mali|Immortalis)[- ]G(?:610|615|620|625|710|715|720|725|730|925|1[- ](?:Ultra|Premium|Pro))(?:\\b|[^0-9].*)");
    }
    static boolean eligible() {
        if(Build.VERSION.SDK_INT<35)return false;
        try{return eligible(BuiltinDrivers.renderer());}catch(Throwable e){return false;}
    }
    static boolean eligible(String renderer) {
        return Build.VERSION.SDK_INT>=35 && supported(Build.VERSION.SDK_INT,Build.HARDWARE,Build.SOC_MANUFACTURER,new File("/dev/kgsl-3d0").exists(),new File("/dev/mali0").exists(),renderer);
    }
    static boolean isPanvk(String file,String label) {
        String lib=file.toLowerCase(Locale.ROOT);
        String name=label.toLowerCase(Locale.ROOT);
        return lib.contains("pan") || name.contains("panvk") || name.contains("panfrost");
    }
    static void configure(Map<String,String> env) {
        configure(env, false);
    }
    static void configure(Map<String,String> env, boolean bachata) {
        env.put("TLOU_NO_BACKGROUND_WARMUP","1");
        env.put("TLOU_VMA_BLOCK_MIB","128");
        env.put("GOW3_RESIDENCY_CHUNKS","0");
        env.put("PANVK_KBASE_GPU_SEMAPHORE_WAITS","0");
        if (bachata) {
            // The 3.2 ICD does not implement MineGraph's SAFE_SUBMIT option.
            env.put("PANVK_KBASE_THREADED_SUBMIT","0");
            return;
        }
        // MineGraph panvk.8: require job completion before resource reuse.
        env.put("PANVK_KBASE_SAFE_SUBMIT","1");
        env.put("PANVK_TLS_SPARSE","0");
        env.put("PANVK_LAZY_CWAIT","0");
        env.put("PANVK_LAZY_VTWAIT","0");
        env.put("PANVK_UPLOAD_CACHE","0");
        env.put("PANVK_TEXTURE_CACHE","0");
        for(String key:new String[]{"PANVK_DEAD_DRAW","PANVK_LOAD_DONTCARE","PANVK_CLEAR_ELIDE","PANVK_CULL_EMPTY_DRAW","PANVK_LOW_QUALITY"})env.put(key,"0");
    }
}