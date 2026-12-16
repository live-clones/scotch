#! /bin/sh
# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# Scotch style: the terminators of a block of touching code line comments are
# aligned on the farthest column that their texts require.
#
# This script reports, and with "-f" corrects, the comment blocks that do not
# obey that rule, through "linter_comment_end.awk". A comment that starts before its
# proper column is reported with a "?" and its block left untouched, as moving
# that comment is the real correction. "linter_comment_begin.sh", which runs before
# this one, does the moving, so such a report only remains for a comment that it
# has itself left aside.
#
# Usage: linter_comment_end.sh [-f] [-m column] [directory ...]
#          -f        : correct the files, instead of only reporting
#          -m column : leave alone the blocks that would reach beyond that
#                      column, so as to review the widest ones separately

lntopts='[-f] [-m column] [directory ...]'  # Argument list, for \"-h\"

. "`dirname \"$0\"`/linter_common.sh"

lntmax="$lntmopt"                                 # Here, "-m" gives a column
lntawk="$lntdir/linter_comment_end.awk"

if test ! -f "$lntawk" ; then
  echo "linter_comment_end.sh: cannot find \"$lntawk\"" >&2
  exit 1
fi
lntawkchk "$lntawk"

lntnbr=0
lntbad=0                                          # Blocks left for a human to settle

for lntnam in `lntfiles "$@"` ; do
  awk -f "$lntawk" -v maxcol="$lntmax" -v check=1 "$lntnam" > "$lnttmp" 2> "$lnttmp.err"
  if test $? -gt 1 ; then
    echo "linter_comment_end.sh: awk failed on \"$lntnam\":" >&2
    cat "$lnttmp.err" >&2
    exit 1
  fi
  if test -s "$lnttmp.err" ; then                  # Blocks left for a human to settle
    cat "$lnttmp.err" >&2
    lntbad=`expr $lntbad + 1`
  fi

  lntcnt=`grep -c . < "$lnttmp"`
  test "$lntcnt" -eq 0 && continue
  lntnbr=`expr $lntnbr + $lntcnt`

  if test -n "$lntfix" ; then
    awk -f "$lntawk" -v maxcol="$lntmax" "$lntnam" > "$lnttmp" 2> /dev/null &&
    cat "$lnttmp" > "$lntnam"
    echo "$lntcnt	$lntnam"
  else
    sed 's|$|	misaligned terminator|' < "$lnttmp" | cut -f1,3
  fi
done

lntdone "$lntnbr" "comment terminator(s) misaligned" "$lntbad" "block(s) left aside, a comment starting too early"
