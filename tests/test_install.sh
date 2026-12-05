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
diff -r $5/original/contents $R/2on1/backups/20261205-000001/atmosphere/contents | grep -v "other-mod\|ABCDEF" | head -3 || true
$B $PACK $STOCK $R restore 20261205-000001
diff -r $5/original $R/atmosphere && echo "restore = original"
$B $PACK $STOCK $R uninstall
echo "files left:"; ( cd $R/atmosphere/contents && find . -type f | sort )
echo "empty folders left:"; find $R/atmosphere/contents -type d -empty
$B $PACK $STOCK $R delete 20261205-000001
$B $PACK $STOCK $R delete 20261205-000002
[ -e $R/2on1 ] && { echo "2on1 folder still there:"; find $R/2on1; } || echo "2on1 folder gone"
