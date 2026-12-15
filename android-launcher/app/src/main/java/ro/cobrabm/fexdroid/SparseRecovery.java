package ro.cobrabm.fexdroid;

import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;

/** Match the installed driver and the terminal sparse-bind failure in the same process. */
final class SparseRecovery {
    private SparseRecovery() {}
    static boolean matches(File log, String driver) {
        if (driver == null || driver.isEmpty() || !log.isFile()) return false;
        try (RandomAccessFile file = new RandomAccessFile(log, "r")) {
            long size = file.length();
            byte[] bytes = new byte[(int)Math.min(size, 16384)];
            file.readFully(bytes);
            String header = new String(bytes, StandardCharsets.UTF_8);
            if (!header.contains("Vulkan: direct driver " + driver + " via ")) return false;
            file.seek(size - bytes.length);
            file.readFully(bytes);
            String tail = new String(bytes, StandardCharsets.UTF_8);
            int site = tail.lastIndexOf(" SubmitPendingArenaBinds: Assertion Failed!");
            return site >= 0 && tail.indexOf("Device lost during submit",site) > site
                    && tail.indexOf("STOP: GPU library assertion failed",site) > site;
        } catch (IOException ignored) {
            return false;
        }
    }
}
