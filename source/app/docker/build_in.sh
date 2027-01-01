#!/bin/bash
# In the container: builds PC5's title piece from /src (HEAD, or the working files with "changed") in the volume /w.
set -euo pipefail
what=$1; here=/w/PC5
git config --global --add safe.directory '*'
mkdir -p $here; rsync -a --delete --exclude .build --exclude .git /src/ $here/
if [ "$what" = plain ]; then git -C /src archive HEAD | tar -x -C $here; rm -f $here/title/pc5_reskate.[ch]; fi
# "test": the same program under a game id of its own, so a test start never meets the player's own game.
if [ "$what" = test ]; then sed -i 's|#define PC5_RESKATE_ID "reskate"|#define PC5_RESKATE_ID "reskate-new"|' $here/title/pc5_reskate.h; grep -q 'reskate-new' $here/title/pc5_reskate.h; sed -i 's|/prefixes/reskate/|/prefixes/reskate-new/|; s|"ReSkate 5"|"ReSkate 5 TEST"|' $here/title/pc5_reskate.c $here/title/pc5_tile.c; ! grep -n 'prefixes/reskate/' $here/title/pc5_*.c; fi
# PC5's own script, but for its package list (this image has what the title needs, not Wine's).
python3 - <<'P'
p='/w/PC5/tools/build.sh'; s=open(p).read()
a='[[ -z $missing ]] || { echo "build.sh: missing packages'; assert s.count(a)==1
s=s.replace(a,'missing=; [[ -z $missing ]] || { echo "build.sh: missing packages'); open(p,'w').write(s)
P
cd $here; PC5_IN_IMAGE=1 PC5_BUILD_DIR=/w/build PC5_RELEASE=/w/release bash tools/build.sh title || { tail -60 /w/build/logs/title.log; exit 1; }
mkdir -p /out/$what; cp /w/build/prospero-win/dist/PPSA11018/{eboot.bin,lapy.elf,pc5child.elf} /out/$what/; sha256sum /out/$what/*
