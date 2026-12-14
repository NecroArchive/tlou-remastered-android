package ro.cobrabm.fexdroid;

import android.content.Context;
import java.io.*;
import java.util.zip.*;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.annotation.Config;
import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=33)
public class FsrStagesTest {
    @Test public void captureIsManualAndExportKeepsFullHdr() throws Exception {
        Context c=RuntimeEnvironment.getApplication();
        File dir=new File(c.getFilesDir(),"tlou/fsr-stages");
        File trigger=new File(dir,"request");
        assertFalse(trigger.exists());
        RunLog.requestFsrStages(c);
        assertTrue(trigger.isFile());
        assertTrue(trigger.delete());
        File hdr=new File(dir,"f000_fsr_1280x720_rgba16f.raw");
        try(RandomAccessFile image=new RandomAccessFile(hdr,"rw")) {
            image.write(73);
            image.setLength(1280L*720*8);
        }
        assertTrue(new File(dir,"f000_motion_640x360_rg16f.raw.part").createNewFile());
        assertTrue(new File(dir,"other.raw").createNewFile());
        assertEquals(1,RunLog.stageCount(c));
        ByteArrayOutputStream out=new ByteArrayOutputStream();
        RunLog.export(c,out);
        int stages=0;
        try(ZipInputStream zip=new ZipInputStream(new ByteArrayInputStream(out.toByteArray()))) {
            ZipEntry e;
            while((e=zip.getNextEntry())!=null) {
                if(!e.getName().startsWith("tlou/fsr-stages/"))continue;
                stages++;
                assertTrue(e.getName().endsWith(hdr.getName()));
                assertEquals(73,zip.read());
                zip.closeEntry();
                assertEquals(hdr.length(),e.getSize());
            }
        }
        assertEquals(1,stages);
    }
}
