from pathlib import Path
s=Path('bench.cpp').read_text()
s=s.replace('for(unsigned n : {0u,4u,64u})','for(unsigned n : {1u,4u,64u})')
s=s.replace('pages.push_back(make_page(prng,coverage==25?4:256,4,dirty_pct==100 && i%4==0));','''{
      auto page=make_page(prng,coverage==25?4:256,4,true);
      if(dirty_pct==25) {
       page.queries.clear();
       for(unsigned j=0;j<4;j++){
        unsigned a=j*1024+prng()%800;
        page.queries.emplace_back(a,a+(locality?4:128));
       }
      }
      pages.push_back(page);
    }''')
s=s.replace(' for(int light:', ' verify_pages();\n for(int light:')
Path('only_fetch.cpp').write_text(s)
