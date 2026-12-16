package ro.cobrabm.fexdroid;

import java.io.File;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.charset.StandardCharsets;
import org.junit.Test;
import org.junit.Rule;
import org.junit.rules.TemporaryFolder;
import static org.junit.Assert.*;

public class TlouContentTest {
    @Rule public TemporaryFolder tmp=new TemporaryFolder();

    private File game(String name,String id,String version,String tree) throws Exception {
        Path dir=tmp.getRoot().toPath().resolve(name);
        Files.createDirectories(dir.resolve("sce_sys"));
        Files.write(dir.resolve("eboot.bin"),new byte[]{1});
        byte[] keys="TITLE_ID\0APP_VER\0".getBytes(StandardCharsets.UTF_8);
        ByteBuffer s=ByteBuffer.allocate(128).order(ByteOrder.LITTLE_ENDIAN);
        s.putInt(0x46535000).putInt(0x101).putInt(52).putInt(52+keys.length).putInt(2);
        s.putInt(0x02040000).putInt(10).putInt(10).putInt(0);
        s.putInt(0x02040009).putInt(6).putInt(6).putInt(10);
        s.put(keys).put((id+"\0"+version+"\0").getBytes(StandardCharsets.UTF_8));
        Files.write(dir.resolve("sce_sys/param.sfo"),s.array());
        if(tree!=null)Files.write(Files.createDirectories(dir.resolve(tree+"build/ps4/main"))
            .resolve("common.psarc"),new byte[]{42});
        return dir.toFile().getCanonicalFile();
    }

    @Test public void splitAndWrongRegion() throws Exception {
        File patch=game("CUSA00552-UPDATE","CUSA00552","01.11",null);
        game("CUSA00556","CUSA00556","01.00","");
        assertEquals(TlouContent.MISSING,assertThrows(IOException.class,
            ()->TlouContent.resolve(patch,null,null)).getMessage());
        File base=game("CUSA00552/app0","CUSA00552","01.00","dvdroot_ps4/");
        for(File selected:new File[]{base,patch}) {
            TlouContent pair=TlouContent.resolve(selected,null,null);
            assertEquals(base,pair.game);
            assertEquals(patch,pair.update);
        }
        assertFalse(TlouContent.hasMain(patch));
        game("copy","CUSA00552","01.00","");
        assertEquals(TlouContent.AMBIGUOUS,assertThrows(IOException.class,
            ()->TlouContent.resolve(patch,null,null)).getMessage());
    }

    @Test public void completeGameAndPreviousLocation() throws Exception {
        File full=game("other/CUSA00552-UPDATE","CUSA00552","01.11","");
        assertNull(TlouContent.resolve(full,null,null).update);
        File patch=game("download/patch","CUSA00552","01.11",null);
        assertEquals(full,TlouContent.resolve(patch,null,full).game);
        assertEquals(patch,TlouContent.resolve(full,patch,null).update);
    }
}
