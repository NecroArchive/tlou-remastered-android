from pathlib import Path
from tempfile import TemporaryDirectory
from windows import read, stable, summarize

sample = """TLOU recorder wait site (5 s): liverpool.cpp:1079 calls=2 total-ms=2.30 publish-ms=0.10 sequence-ms=2.20
TLOU final copy site liverpool.cpp:1079 before-ms=1.000 callback-ms=0.200 tail-ms=0.600 unknown-ms=0.400
TLOU CPU critical: main=0.0% command=91.0% draw=0.0% recorder=41.0%
TLOU frame summary: 40.0 flips/s worst=29ms compiles=0 main-compile=0.0ms worker-compile=0.0ms pending-draws=0
TLOU transfers: uploads=60.2MiB batches=3000; waits over 5.00s: host-copies=1.0ms
"""
counts = "TLOU coverage: frames=200 memo-requested=1 in-flight=100 fetch-scanned=2\n"
with TemporaryDirectory() as tmp:
    f = Path(tmp)/'runtime.log'
    f.write_text(sample.replace('compiles=0','compiles=2') + counts +
                 sample + counts + sample + counts.replace('200','555') + sample)
    rows = list(read(f))
    assert len(rows)==4 and not stable(rows[0],'heavy')
    assert stable(rows[1],'heavy') and not stable(rows[1],'light')
    assert rows[1]['counts']['fetch-scanned']==2
    assert not any('counts' in r for r in rows[2:])
    assert abs(sum(rows[1]['split'][0][1].values()) - rows[1]['sites'][0][1]['sequence-ms'])<1e-9
    assert summarize(rows[1:3])==25
