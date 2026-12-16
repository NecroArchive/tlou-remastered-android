package ro.cobrabm.fexdroid;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.util.LinkedHashSet;
import java.util.Set;

/** Resolve a split dump before preparing or compiling it. Never copy an inferred update. */
final class TlouContent {
    static final String MISSING="Dados do jogo base ausentes. Selecione a pasta com build/ps4/main e instale o update do mesmo CUSA.";
    static final String AMBIGUOUS="Várias pastas compatíveis. Selecione o jogo base e instale o update manualmente.";
    final File game, update;

    private TlouContent(File game,File update) {
        this.game=game;
        this.update=update;
    }

    static boolean hasMain(File root) {
        for(String prefix:new String[]{"","dvdroot_ps4/"}) {
            File main=new File(root,prefix+"build/ps4/main");
            if(!main.isDirectory())continue;
            try(java.nio.file.DirectoryStream<java.nio.file.Path> entries=Files.newDirectoryStream(main.toPath())) {
                for(java.nio.file.Path f:entries)
                    if(Files.isDirectory(f) || (Files.isRegularFile(f) && Files.size(f)>0))return true;
            } catch(IOException | SecurityException ignored) {}
        }
        return false;
    }

    private static void candidate(Set<File> found,File dir,File selected,String title,boolean wantBase) {
        try {
            if(!new File(dir,"sce_sys/param.sfo").isFile() || !new File(dir,"eboot.bin").isFile())return;
            File real=dir.getCanonicalFile();
            if(real.equals(selected) || !title.equals(Ps4SfoVersion.titleId(real)))return;
            if(wantBase) {
                if(!hasMain(real))return;
                Ps4SfoVersion.fromFolder(real);
            } else if(!"1.11".equals(Ps4SfoVersion.fromFolder(real)))return;
            found.add(real);
        } catch(IOException | SecurityException ignored) {
            // An unrelated or unreadable sibling must never become a game source.
        }
    }

    static TlouContent resolve(File selected,File explicit,File remembered) throws IOException {
        File root=selected.getCanonicalFile();
        boolean wantBase=!hasMain(root);
        if(explicit!=null) {
            if(wantBase)throw new IOException(MISSING);
            return new TlouContent(root,explicit);
        }
        String version=Ps4SfoVersion.fromFolder(root);
        if(!wantBase && !"1.00".equals(version))return new TlouContent(root,null);
        if(wantBase && !"1.11".equals(version))throw new IOException(MISSING);
        String title=Ps4SfoVersion.titleId(root);
        Set<File> found=new LinkedHashSet<>();
        if(wantBase && remembered!=null)candidate(found,remembered,root,title,true);
        File parent=root.getParentFile();
        if("app0".equalsIgnoreCase(root.getName()) && parent!=null)parent=parent.getParentFile();
        if(parent!=null) {
            File[] siblings=parent.listFiles();
            if(siblings!=null)for(File dir:siblings) {
                String name=dir.getName().toUpperCase(java.util.Locale.ROOT);
                if(!wantBase && !(name.equals(title+"-UPDATE") || name.equals(title+"_UPDATE")))continue;
                if(!dir.isDirectory() || Files.isSymbolicLink(dir.toPath()))continue;
                candidate(found,dir,root,title,wantBase);
                candidate(found,new File(dir,"app0"),root,title,wantBase);
            }
        }
        if(found.size()>1)throw new IOException(AMBIGUOUS);
        if(found.isEmpty()) {
            if(wantBase)throw new IOException(MISSING);
            return new TlouContent(root,null);
        }
        File other=found.iterator().next();
        return wantBase?new TlouContent(other,root):new TlouContent(root,other);
    }
}
