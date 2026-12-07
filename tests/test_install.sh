#!/bin/zsh
# usage: test_install.sh <pack> <stock-romfs> <basic-out> <full build dir with atmosphere/> <tmp>
set -e
PACK=$1 STOCK=$2 BASIC=$3/atmosphere/contents FULL=$4/atmosphere/contents R=$5/sd
B=$(dirname $0)/../build-host/host_install
rm -rf $R $5/original; mkdir -p $R/atmosphere/contents
cp -R $FULL/ $R/atmosphere/contents/
echo keep > $R/atmosphere/contents/0100000000001000/romfs/other-mod.txt     # someone else's file
mkdir -p $R/atmosphere/contents/0100000000ABCDEF; echo x > $R/atmosphere/contents/0100000000ABCDEF/flag
cp -R $R/atmosphere $5/original
$B $PACK $STOCK $R install
# managed files now = the basic build; others untouched
( cd $BASIC && find . -type f | sort ) > $5/want
( cd $R/atmosphere/contents && find . -type f ! -name other-mod.txt ! -path './0100000000ABCDEF/*' | sort ) > $5/have
diff $5/want $5/have && echo "file set = basic build"
( cd $BASIC && for f in $(find . -type f); do cmp -s $f $R/atmosphere/contents/$f || echo "DIFF $f"; done )
[ -f $R/atmosphere/contents/0100000000001000/romfs/other-mod.txt ] && echo "other mod kept"
diff -r $5/original/contents $R/switch/2on1/backups/20261205-000001/atmosphere/contents | grep -v "other-mod\|ABCDEF" | head -3 || true
[ "$(cat $R/switch/2on1/backups/20261205-000001/info.txt)" = "system 23.5.0" ] && echo "backup records system 23.5.0"
$B $PACK $STOCK $R restore 20261205-000001
diff -r $5/original $R/atmosphere && echo "restore = original"
$B $PACK $STOCK $R uninstall
echo "files left:"; ( cd $R/atmosphere/contents && find . -type f | sort )
echo "empty folders left:"; find $R/atmosphere/contents -type d -empty
$B $PACK $STOCK $R delete 20261205-000001
$B $PACK $STOCK $R delete 20261205-000002
[ -e $R/2on1 ] && { echo "2on1 folder still there:"; find $R/2on1; } || echo "2on1 folder gone"
# ---- parts (optional 6th/7th args: successor .zs folder, Pro sound reference outputs) ----
[ -z "$6" ] && exit 0
NS2=$6 REF=$7
rm -rf $R; mkdir -p $R/atmosphere/contents
$B $PACK $STOCK $R parts 6        # HOME + lock screen only (palette comes with them)
( cd $R/atmosphere/contents && find . -type f | sort | sed 's#^\./##' ) > $5/have
( cd $BASIC && find . -type f | sort | sed 's#^\./##' | grep -E '^010000000000081E/|^0100000000001000/(fsmitm|romfs/lyt/)' | grep -v 'lyt/Set.szs' ) > $5/want
diff $5/want $5/have && echo "parts 6: HOME + lock screen + palette only"
$B $PACK $STOCK $R parts e000 $NS2  # sounds only
( cd $R/atmosphere/contents && find . -type f -name '*.bfsar' -o -name '*.raw' | wc -l | tr -d ' ' ) | read N; echo "sound files: $N"
for f in $REF/*; do b=$(basename $f); p=$(find $R/atmosphere/contents -name $b); cmp -s $f $p || echo "DIFF $b"; done; echo "sounds = PC build"
[ ! -e $R/atmosphere/contents/010000000000081E ] && echo "no palette without layout parts"
$B $PACK $STOCK $R parts fffe $NS2  # everything
cmp -s $REF/myPage.bfsar $R/atmosphere/contents/0100000000001013/romfs/sound/myPage.bfsar && echo "myPage = Pro version"
( cd $BASIC && for f in $(find . -type f ! -name myPage.bfsar); do cmp -s $f $R/atmosphere/contents/$f || echo "DIFF $f"; done ); echo "layouts = basic build"
$B $PACK $STOCK $R parts 0 2>&1 | grep -q "nothing is chosen" && echo "empty choice refused"
# Pro icons: files checked against the reference SHA-1s in the pack (host_install is strict)
$B $PACK $STOCK $R parts 11ffe $NS2 | grep -q "parts ok" && echo "Pro icons = reference"
for f in 0100000000001000/romfs/lyt/Flaunch.szs 0100000000001000/romfs/lyt/Notification.szs 0100000000001000/romfs/lyt/Set.szs \
         0100000000001004/romfs/lyt/DataErase.szs 010000000000100D/romfs/lyt/PhotoViewer.szs; do
    cmp -s $FULL/$f $R/atmosphere/contents/$f || echo "DIFF from full build: $f"; done; echo "icon-only files = full build"
cmp -s $BASIC/0100000000001000/romfs/lyt/Entrance.szs $R/atmosphere/contents/0100000000001000/romfs/lyt/Entrance.szs && echo "HUD files stay basic"
$B $PACK $STOCK $R parts 10000 $NS2 2>&1 | grep -q "nothing is chosen" && echo "icons alone refused"
$B $PACK $STOCK $R parts 11ffe 2>&1 | grep -q "successor icons are missing" && echo "icons without files refused"
# Pro HUD digits, alone and with the icons
$B $PACK $STOCK $R parts 21ffe $NS2 | grep -q "parts ok" && echo "Pro HUD = reference"
cmp -s $FULL/0100000000001000/romfs/lyt/Entrance.szs $R/atmosphere/contents/0100000000001000/romfs/lyt/Entrance.szs && echo "lock screen = full build"
$B $PACK $STOCK $R parts 31ffe $NS2 | grep -q "parts ok" && echo "Pro icons + HUD = reference"
( cd $FULL && for f in $(find . -name '*.szs'); do cmp -s $f $R/atmosphere/contents/$f || echo "DIFF from full build: $f"; done ); echo "all layouts checked against the full build"
