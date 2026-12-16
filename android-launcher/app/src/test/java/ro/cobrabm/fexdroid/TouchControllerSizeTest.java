package ro.cobrabm.fexdroid;

import android.app.Application;
import android.content.Context;
import android.content.SharedPreferences;
import java.lang.reflect.Method;
import org.junit.Before;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.annotation.Config;
import static org.junit.Assert.*;

/** Scale drawing and touch targets together without changing saved button locations. */
@RunWith(RobolectricTestRunner.class)
@Config(sdk=30, application=Application.class)
public class TouchControllerSizeTest {
    private Application context;
    private SharedPreferences settings;
    private TouchControllerOverlay overlay;
    private Method hit;

    @Before public void setUp() throws Exception {
        context=RuntimeEnvironment.getApplication();
        settings=PortSettings.prefs(context);
        settings.edit().clear().putString("control_style","classic").commit();
        context.getSharedPreferences("gow3",Context.MODE_PRIVATE).edit().clear().commit();
        overlay=new TouchControllerOverlay(context,null,false);
        hit=TouchControllerOverlay.class.getDeclaredMethod("hit",float.class,float.class);
        hit.setAccessible(true);
    }

    private String hitAt(float x,float y) throws Exception {
        return (String)hit.invoke(overlay,x,y);
    }

    @Test public void defaultControlsAreLargerAndHitboxesFollowLiveGlobalSetting() throws Exception {
        // CROSS is centered at (1120,545); this tap is 54 layout pixels away.
        assertEquals("cross",hitAt(1120f,599f)); // 120% default
        settings.edit().putInt("control_size",100).commit();
        assertNull(hitAt(1120f,599f)); // original 48-pixel hit radius
        settings.edit().putInt("control_size",160).commit();
        assertEquals("cross",hitAt(1120f,615f)); // 70-pixel gap is now in bounds
        settings.edit().putInt("control_size",75).commit();
        assertNull(hitAt(1120f,599f)); // smaller hitbox too
    }

    @Test public void globalSizeDoesNotMoveAnExistingCustomButton() throws Exception {
        SharedPreferences positions=context.getSharedPreferences("gow3",Context.MODE_PRIVATE);
        positions.edit().putFloat("overlay_x_cross",800f)
                        .putFloat("overlay_y_cross",300f).commit();
        overlay=new TouchControllerOverlay(context,null,false);
        assertEquals("cross",hitAt(800f,355f)); // 120%, persisted position
        assertNull(hitAt(1120f,545f)); // no longer at its default location
        settings.edit().putInt("control_size",100).commit();
        assertNull(hitAt(800f,355f)); // same center, smaller radius
        assertEquals("cross",hitAt(800f,300f));
    }

    @Test public void actionLayoutUsesSeparatePositionsAndWidescreenHitTargets() throws Exception {
        settings.edit().putString("control_style","action").putInt("control_size",100).commit();
        overlay=new TouchControllerOverlay(context,null,false);
        overlay.layout(0,0,1600,720);
        assertEquals("triangle",hitAt(1166f,273f));
        assertEquals("leftstick",hitAt(146f,532f));
        assertEquals("rightstick",hitAt(830f,532f));
        assertEquals("l3",hitAt(284f,551f));
        assertEquals("r3",hitAt(960f,551f));
        assertEquals("shake",hitAt(640f,628f));
        assertEquals("selector_2",hitAt(200f,414f));
        assertEquals("left",TouchControllerOverlay.selectorDirection("selector_left"));
        assertEquals("right",TouchControllerOverlay.selectorDirection("selector_0"));
        assertEquals("down",TouchControllerOverlay.selectorDirection("selector_1"));
        assertEquals("down",TouchControllerOverlay.selectorDirection("selector_2"));
        assertEquals("up",TouchControllerOverlay.selectorDirection("selector_3"));
        assertEquals("right",TouchControllerOverlay.selectorDirection("selector_right"));
        settings.edit().putString("control_style","classic").commit();
        overlay=new TouchControllerOverlay(context,null,false);
        assertEquals("cross",hitAt(1120f,545f));
    }

    @Test public void scalePreferenceIsClampedWithoutErasingIt() throws Exception {
        settings.edit().putInt("control_size",1000).commit();
        assertEquals("cross",hitAt(1120f,615f)); // capped at 160%
        settings.edit().putInt("control_size",-10).commit();
        assertNull(hitAt(1120f,599f)); // floored at 75%
        assertEquals(-10,settings.getInt("control_size",0)); // keep preference intact
    }

    @Test public void balancedLayoutAndLegacyEdits() throws Exception {
        settings.edit().clear().commit();
        SharedPreferences legacy=context.getSharedPreferences("tlou_action_touch_v3",Context.MODE_PRIVATE);
        legacy.edit().clear().commit();
        assertEquals("balanced",TouchControllerOverlay.defaultStyle(context));
        for(int width:new int[]{1280,1600,1720}) {
            for(int size:new int[]{75,100,130}) {
                settings.edit().putInt("control_size",size).commit();
                overlay=new TouchControllerOverlay(context,null,false);
                overlay.layout(0,0,width,720);
                assertEquals("leftstick",hitAt(162,530));
                assertEquals("rightstick",hitAt(758,530));
                assertEquals("l2",hitAt(92,100));
                assertEquals("l1",hitAt(950,530));
                assertNull(hitAt(248,100));
                assertEquals("shake",hitAt(1120,642));
                assertEquals("r2",hitAt(1188,100));
                assertEquals("triangle",hitAt(1096,252));
                assertEquals("circle",hitAt(1204,370));
                assertEquals("cross",hitAt(1096,488));
                assertEquals("square",hitAt(988,370));
                assertEquals("selector_2",hitAt(181,242));
                assertNull(hitAt(110,352));
                assertNull(hitAt(222,352));
                for(int i=0;i<4;i++) {
                    float x=166f+(i-1.5f)*59f*Math.min(size/100f,1.15f)*1280f/width;
                    assertEquals("selector_"+i,hitAt(x,242));
                }
                assertNull(hitAt(640,360));
            }
        }
        legacy.edit().putFloat("overlay_x_cross",720f).commit();
        assertEquals("action",TouchControllerOverlay.defaultStyle(context));
        legacy.edit().clear().commit();
    }

    @Test @Config(sdk=35) public void panvkDefaultAndRecovery() throws Exception {
        BuiltinDrivers.ensurePanvk(context,false);
        String path=settings.getString("driver_path","");
        java.io.File lib=new java.io.File(path);
        assertEquals("libvulkan_panfrost.so",lib.getName());
        assertEquals(OnlineDrivers.PANVK.sha,lib.getParentFile().getName());
        assertEquals(28150728L,lib.length());
        settings.edit().putString("driver_path","").putString("driver_name","System").commit();
        BuiltinDrivers.ensurePanvk(context,false);
        assertEquals(path,settings.getString("driver_path",""));
        assertTrue(lib.delete());
        BuiltinDrivers.ensurePanvk(context,false);
        assertTrue(lib.isFile());
        java.io.File custom=java.io.File.createTempFile("panvk",".so",context.getFilesDir());
        settings.edit().putString("driver_path",custom.getAbsolutePath()).commit();
        BuiltinDrivers.ensurePanvk(context,false);
        assertEquals(custom.getAbsolutePath(),settings.getString("driver_path",""));
        BuiltinDrivers.ensurePanvk(context,true);
        assertEquals(path,settings.getString("driver_path",""));
    }

    @Test public void driversAndSwap() {
        for(String gpu:new String[]{"Adreno (TM) 750","Adreno 830","Adreno(TM) 840"})
            assertTrue(BuiltinDrivers.supportsPerformance(gpu));
        for(String gpu:new String[]{"Adreno 650","Mali-G720","Immortalis-G720",""})
            assertFalse(BuiltinDrivers.supportsPerformance(gpu));
        assertTrue(MaliSupport.supported(37,"mt6991","MediaTek",false,true,"Mali-G925-Immortalis MC11"));
        assertTrue(MaliSupport.supported(35,"mt6991","MediaTek",false,true,"Immortalis-G925"));
        assertFalse(MaliSupport.supported(37,"mt6991","MediaTek",false,true,"Mali-G9250"));
        assertFalse(MaliSupport.supported(37,"mt6991","MediaTek",false,false,"Mali-G925"));
        assertTrue(MaliSupport.supported(35,"mt6899","MediaTek",false,true,"Mali-G720 MC7"));
        assertTrue(MaliSupport.supported(35,"mt6899","MediaTek",false,true,"Mali-G625"));
        assertTrue(MaliSupport.supported(36,"mt6993","MediaTek",false,true,"Mali-G1-Ultra"));
        assertFalse(MaliSupport.supported(35,"exynos","Samsung",false,true,"Mali-G720"));
        assertFalse(MaliSupport.supported(34,"mt6899","MediaTek",false,true,"Mali-G720"));
        assertTrue(MaliSupport.isPanvk("driver-123.so","libvulkan_panfrost.so"));
        assertFalse(MaliSupport.isPanvk("libvulkan_freedreno.so",BuiltinDrivers.PERFORMANCE_NAME));
        java.util.Map<String,String> env=new java.util.HashMap<>();
        for(boolean on:new boolean[]{false,true,false}) {
            settings.edit().putBoolean("swap_rb",on).commit();
            PortSettings.environment(context,env);
            assertEquals(on?"1":"0",env.get("GOW3_SWAP_RB"));
        }
    }
}
