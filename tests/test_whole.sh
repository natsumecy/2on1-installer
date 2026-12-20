#!/bin/zsh
# Whole titles (install.h, whole_title): a title that gets a file gets all its stock files, backups
# leave the unchanged stock copies out, uninstall removes them, restore puts them back.
# usage: test_whole.sh <pack> <stock-romfs> <tmp>
set -e
PACK=$1 T=$3 R=$3/sd ST=$3/stock
B=$(dirname $0)/../build-host/host_install
rm -rf $T; mkdir -p $T $R/atmosphere/contents
cp -R $2/ $ST/
P=0100000000001007/romfs/extra/Fake.bin H=0100000000001000/romfs/extra/Fake.bin
mkdir -p $ST/${P:h} $ST/${H:h}
head -c 4096 /dev/urandom > $ST/$P; cp $ST/$P $ST/$H
export WHOLE=1
$B $PACK $ST $R install > /dev/null
C=$R/atmosphere/contents
cmp -s $ST/$P $C/$P && echo "playerSelect: other stock file copied"
[ ! -e $C/$H ] && echo "HOME: not written whole"
$B $PACK $ST $R install > /dev/null                    # backs up the first install
K=$R/switch/2on1/backups/20261205-000001/atmosphere/contents
[ ! -e $K/$P ] && echo "backup: stock copy left out"
[ -e $K/0100000000001007/romfs/lyt/Psl.szs ] && echo "backup: changed file kept"
$B $PACK $ST $R uninstall > /dev/null
[ ! -e $C/0100000000001007 ] && echo "uninstall: playerSelect folder removed"
$B $PACK $ST $R restore 20261205-000001 > /dev/null
cmp -s $ST/$P $C/$P && echo "restore: stock copy back"
cmp -s $K/0100000000001007/romfs/lyt/Psl.szs $C/0100000000001007/romfs/lyt/Psl.szs && echo "restore: changed file back"
