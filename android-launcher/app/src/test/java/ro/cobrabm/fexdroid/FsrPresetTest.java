package ro.cobrabm.fexdroid;

import android.content.Context;
import android.content.SharedPreferences;
import java.util.HashMap;
import java.util.Map;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.annotation.Config;
import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=33)
public class FsrPresetTest {
    @Test public void presetsDriveAotVulkanAndPresentationTogether() {
        Context context=RuntimeEnvironment.getApplication();
        SharedPreferences p=PortSettings.prefs(context);
        Map<String,String> env=new HashMap<>();
        p.edit().clear().putString("resolution","360").putString("upscaler","fsr3").commit();
        for(String[] row:new String[][]{
            {"quality","720","540","960x540","1280x720"},
            {"performance","720","360","640x360","1280x720"},
            {"quality","1080","720","1280x720","1920x1080"},
            {"performance","1080","540","960x540","1920x1080"}}) {
            p.edit().putString("fsr3_preset",row[0]).putString("fsr3_output",row[1]).commit();
            String guest="720".equals(row[1])?"720":"original";
            assertEquals(guest,PortSettings.effectiveResolution(p));
            assertEquals(row[2],PortSettings.fsrRenderResolution(p));
            PortSettings.environment(context,env,guest);
            assertEquals("native-hud-fsr",env.get("TLOU_HOST_SCENE_MODE"));
            assertEquals(row[4],env.get("TLOU_EXPECT_SCENE_SIZE"));
            assertEquals(row[4],env.get("GOW3_MOVIE_SIZE"));
            assertEquals("fsr3",env.get("GOW3_UPSCALER"));
            assertEquals("0",env.get("GOW3_FSR1"));
            assertEquals(row[3],env.get("GOW3_RENDER_RES"));
            assertEquals(row[4],env.get("GOW3_OUTPUT_RES"));
            env.put("GOW3_SCREEN_W","2480");
            env.put("GOW3_SCREEN_H","1116");
            TlouDevicePolicy.configureFsrPresent(env);
            assertEquals(row[4],env.get("GOW3_SCREEN_W")+"x"+env.get("GOW3_SCREEN_H"));
        }
        PortSettings.environment(context,env,"360");
        assertEquals("off",env.get("GOW3_UPSCALER"));
        assertFalse(env.containsKey("GOW3_RENDER_RES"));
        p.edit().putString("upscaler","off").commit();
        assertEquals("360",PortSettings.effectiveResolution(p));
    }
}
