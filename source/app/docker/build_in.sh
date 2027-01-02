#!/bin/bash
# In the container: builds PC5's title piece from /src (HEAD, or the working files with "changed") in the volume /w.
set -euo pipefail
what=$1; here=/w/PC5
git config --global --add safe.directory '*'
mkdir -p $here; rsync -a --delete --exclude .build --exclude .git /src/ $here/
if [ "$what" = plain ]; then git -C /src archive HEAD | tar -x -C $here; rm -f $here/title/pc5_reskate.[ch]; fi
# "test": the same program under a game id of its own, so a test start never meets the player's own game.
if [ "$what" = test ]; then sed -i 's|#define PC5_RESKATE_ID "reskate"|#define PC5_RESKATE_ID "reskate-new"|' $here/title/pc5_reskate.h; grep -q 'reskate-new' $here/title/pc5_reskate.h; sed -i 's|/prefixes/reskate/|/prefixes/reskate-new/|; s|"ReSkate 5"|"ReSkate 5 TEST"|' $here/title/pc5_reskate.c $here/title/pc5_tile.c; ! grep -n 'prefixes/reskate/' $here/title/pc5_*.c; fi
# "first": the real app and game id, but everything in an empty folder of its own, as on a console that never had PC5.
if [ "$what" = first ]; then
  sed -i 's|/data/prospero-win/|/data/reskate-first/|g' $here/title/pc5_reskate.c
  cat > $here/patches/prospero-win/0278-test-root.patch <<'Q'
From 0000000000000000000000000000000000000278 Mon Sep 17 00:00:00 2001
From: ReSkate 5 <pc5@localhost>
Date: Fri, 1 Jan 2027 19:10:00 +0000
Subject: [PATCH] test: a data folder of its own

---
diff --git a/native/wine64_main.c b/native/wine64_main.c
--- a/native/wine64_main.c
+++ b/native/wine64_main.c
@@ -208,3 +208,3 @@
 #ifndef PW_WINE64_ROOT_DATA
-#define PW_WINE64_ROOT_DATA "/data/prospero-win"            /* when /data is granted */
+#define PW_WINE64_ROOT_DATA "/data/reskate-first"           /* when /data is granted */
 #endif
-- 
2.50.0

Q
fi
# PC5's own script, but for its package list (this image has what the title needs, not Wine's).
python3 - <<'P'
p='/w/PC5/tools/build.sh'; s=open(p).read()
a='[[ -z $missing ]] || { echo "build.sh: missing packages'; assert s.count(a)==1
s=s.replace(a,'missing=; [[ -z $missing ]] || { echo "build.sh: missing packages'); open(p,'w').write(s)
P
# "lean": without PC5's library, stores and installers; ReSkate 5's own message screen instead.
if [ "$what" = lean ]; then sed -i "s/-DPW_PC5=1 /-DPW_PC5=1 -DRESKATE_LEAN=1 /" $here/tools/build.sh; grep -q RESKATE_LEAN $here/tools/build.sh
python3 - <<'P'
p='/w/PC5/tools/build.sh'; s=open(p).read(); a='PW_FOUNDATION_READY=1 tools/build_native.sh)'; assert s.count(a)==1
s=s.replace(a,"PW_FOUNDATION_READY=1 bash -c 'sed \"s|--eh-frame-hdr -e _start|--eh-frame-hdr --gc-sections -Map=/w/build/lean.map -e _start|\" tools/build_native.sh > tools/build_native_lean.sh && grep -q gc-sections tools/build_native_lean.sh && bash tools/build_native_lean.sh')"); open(p,'w').write(s)
P
fi
cd $here; PC5_IN_IMAGE=1 PC5_BUILD_DIR=/w/build PC5_RELEASE=/w/release bash tools/build.sh title || { tail -60 /w/build/logs/title.log; exit 1; }
mkdir -p /out/$what; cp /w/build/prospero-win/dist/PPSA11018/{eboot.bin,lapy.elf,pc5child.elf} /out/$what/; if [ "$what" = lean ]; then cp /w/build/lean.map /out/lean/; fi
sha256sum /out/$what/*
