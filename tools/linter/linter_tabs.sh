#! /bin/sh
# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# Scotch style: tabulations are never used in the source code.
#
# This script replaces them by blanks, up to the next multiple of eight columns,
# which is what every editor and terminal shows by default and therefore
# preserves the layout that the author of the line saw. Replacing each
# tabulation by eight blanks instead would shift the text of the line.
#
# Since tabulations make every column computation meaningless, this script is
# run before the other ones.
#
# Usage: linter_tabs.sh [-f] [directory ...]
#          -f : correct the files, instead of only reporting

. "`dirname \"$0\"`/linter_common.sh"

lntnbr=0

for lntnam in `lntfiles "$@"` ; do
  lntcnt=`grep -c "	" "$lntnam"`
  test "$lntcnt" -eq 0 && continue
  lntnbr=`expr $lntnbr + $lntcnt`
  if test -n "$lntfix" ; then
    expand -t 8 "$lntnam" > "$lnttmp" && cat "$lnttmp" > "$lntnam"
    echo "$lntcnt	$lntnam"
  else
    grep -n "	" "$lntnam" | sed "s|^\([0-9]*\):.*|$lntnam:\1	tabulation|"
  fi
done

lntdone "$lntnbr" "line(s) holding a tabulation"
