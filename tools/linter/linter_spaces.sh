#! /bin/sh
# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# Scotch style: a line never ends with blanks.
#
# This script removes the blanks that precede the end of a line. As they alter
# the apparent length of the lines, this script is run before those that
# compute columns.
#
# Usage: linter_spaces.sh [-f] [directory ...]
#          -f : correct the files, instead of only reporting

. "`dirname \"$0\"`/linter_common.sh"

lntnbr=0

for lntnam in `lntfiles "$@"` ; do
  lntcnt=`grep -c "[ 	]$" "$lntnam"`
  test "$lntcnt" -eq 0 && continue
  lntnbr=`expr $lntnbr + $lntcnt`
  if test -n "$lntfix" ; then
    sed 's/[ 	][ 	]*$//' "$lntnam" > "$lnttmp" && cat "$lnttmp" > "$lntnam"
    echo "$lntcnt	$lntnam"
  else
    grep -n "[ 	]$" "$lntnam" | sed "s|^\([0-9]*\):.*|$lntnam:\1	trailing blank|"
  fi
done

lntdone "$lntnbr" "line(s) ending with a blank"
