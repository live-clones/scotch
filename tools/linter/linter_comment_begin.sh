#! /bin/sh
# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# Scotch style: a code line comment starts at column 50, or one character after
# longer code.
#
# This script reports, and with "-f" corrects, the code line comments that do not
# start at that column, through "linter_comment_begin.awk", in either direction and
# however far out they are. The one gap that is deliberate, and is reported with
# a "?" and left alone, is a single blank between the code and a comment that
# starts well short of column 50: such a comment is glued to the code, the way a
# marker or a "TODO" note is.
#
# It has to run after "linter_parentheses.sh", which shifts a trailing comment to
# the left along with the padding that it removes, and before
# "linter_comment_end.sh", which aligns the terminators of the comments once they
# start where they should.
#
# Usage: linter_comment_begin.sh [-f] [-m column] [directory ...]
#          -f        : correct the files, instead of only reporting
#          -m column : a comment one blank after the code and starting before
#                      that column is held to be glued to it, and left alone

lntopts='[-f] [-m column] [directory ...]'  # Argument list, for \"-h\"

. "`dirname \"$0\"`/linter_common.sh"

lntmax="$lntmopt"                                 # Here, "-m" gives a column
lntawk="$lntdir/linter_comment_begin.awk"

if test ! -f "$lntawk" ; then
  echo "linter_comment_begin.sh: cannot find \"$lntawk\"" >&2
  exit 1
fi
lntawkchk "$lntawk"

lntnbr=0
lntglu=0                                          # Comments left for a human to settle

for lntnam in `lntfiles "$@"` ; do
  awk -f "$lntawk" -v gluecol="$lntmax" -v check=1 "$lntnam" > "$lnttmp" 2> "$lnttmp.err"
  if test $? -gt 1 ; then
    echo "linter_comment_begin.sh: awk failed on \"$lntnam\":" >&2
    cat "$lnttmp.err" >&2
    exit 1
  fi
  if test -s "$lnttmp.err" ; then                 # Comments left for a human to settle
    cat "$lnttmp.err" >&2
    lntglu=`expr $lntglu + \`grep -c . < "$lnttmp.err"\``
  fi

  lntcnt=`grep -c . < "$lnttmp"`
  test "$lntcnt" -eq 0 && continue
  lntnbr=`expr $lntnbr + $lntcnt`

  if test -n "$lntfix" ; then
    awk -f "$lntawk" -v gluecol="$lntmax" "$lntnam" > "$lnttmp" 2> /dev/null &&
    cat "$lnttmp" > "$lntnam"                     # By copy, so as to keep the file mode
    echo "$lntcnt	$lntnam"
  else
    sed 's|$|	comment not at its proper column|' < "$lnttmp" | cut -f1,3
  fi
done

lntdone "$lntnbr" "comment(s) not at their proper column" "$lntglu" "comment(s) glued to the code, left alone"
