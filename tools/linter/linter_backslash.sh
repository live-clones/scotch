#! /bin/sh
# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# Scotch style: the trailing backslashes of a continuation block, that is, of a
# maximal run of consecutive lines that all end with a backslash, are aligned on
# a single column.
#
# This script reports, and with "-f" corrects, the blocks that do not obey that
# rule, through "linter_backslash.awk". A block is widened, never narrowed, so
# that the grouping of several blocks on a shared column, which is done by hand,
# is preserved. A block that holds a string literal spanning one of its lines is
# reported with a "?" and left untouched, since padding it would change the
# string.
#
# Usage: linter_backslash.sh [-f] [directory ...]
#          -f : correct the files, instead of only reporting

. "`dirname \"$0\"`/linter_common.sh"

lntawk="$lntdir/linter_backslash.awk"

if test ! -f "$lntawk" ; then
  echo "linter_backslash.sh: cannot find \"$lntawk\"" >&2
  exit 1
fi
lntawkchk "$lntawk"

lntnbr=0
lntbad=0                                          # Blocks left for a human to settle

for lntnam in `lntfiles "$@"` ; do
  awk -f "$lntawk" -v check=1 "$lntnam" > "$lnttmp" 2> "$lnttmp.err"
  if test $? -gt 1 ; then
    echo "linter_backslash.sh: awk failed on \"$lntnam\":" >&2
    cat "$lnttmp.err" >&2
    exit 1
  fi
  if test -s "$lnttmp.err" ; then                 # Blocks left for a human to settle
    cat "$lnttmp.err" >&2
    lntbad=`expr $lntbad + 1`
  fi

  lntcnt=`grep -c . < "$lnttmp"`
  test "$lntcnt" -eq 0 && continue
  lntnbr=`expr $lntnbr + $lntcnt`

  if test -n "$lntfix" ; then
    awk -f "$lntawk" "$lntnam" > "$lnttmp" 2> /dev/null &&
    cat "$lnttmp" > "$lntnam"
    echo "$lntcnt	$lntnam"
  else
    awk -F'	' '{ printf "%s\t%s of %s backslash(es) to realign on column %s\n", $1, $3, $4, $2 }' < "$lnttmp"
  fi
done

lntdone "$lntnbr" "continuation block(s) misaligned" "$lntbad" "block(s) holding a string that spans a line"
