#! /bin/sh
# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# Scotch style: a line that starts a statement is indented by an even number of
# blanks, since every nesting level adds two of them.
#
# This script reports the lines that do not obey that rule, through
# "linter_indent.awk". Only a line whose first non-blank character is that of a
# name is considered, and only when the statement above it is finished, so that
# the clauses of a "for" header or of an argument list, which are aligned by
# hand on any column at all, are left alone.
#
# This script does not correct, and takes no "-f": the rule bears on the parity
# of the column, not on its value, so a line may have to move one column to the
# left or one to the right, and only the nesting level of the enclosing blocks,
# which the rule does not consider, tells which.
#
# Usage: linter_indent.sh [directory ...]

lntopts='[directory ...]'

. "`dirname \"$0\"`/linter_common.sh"

if test -n "$lntfix" ; then
  echo "`basename \"$0\"`: nothing can be corrected automatically, see the header" >&2
  exit 1
fi

lntawk="$lntdir/linter_indent.awk"

if test ! -f "$lntawk" ; then
  echo "linter_indent.sh: cannot find \"$lntawk\"" >&2
  exit 1
fi
lntawkchk "$lntawk"

lntnbr=0

for lntnam in `lntfiles "$@"` ; do
  awk -f "$lntawk" "$lntnam" > "$lnttmp" 2> "$lnttmp.err"
  if test $? -gt 1 ; then
    echo "linter_indent.sh: awk failed on \"$lntnam\":" >&2
    cat "$lnttmp.err" >&2
    exit 1
  fi

  lntcnt=`grep -c . < "$lnttmp"`
  test "$lntcnt" -eq 0 && continue
  lntnbr=`expr $lntnbr + $lntcnt`

  awk -F'	' '{ printf "%s\tstatement starts at odd column %s\n", $1, $2 }' < "$lnttmp"
done

lntdone "$lntnbr" "statement(s) indented by an odd number of blanks"
