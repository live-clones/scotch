#! /bin/sh
# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# Scotch style: a "return" statement is padded so as to align its opening
# parenthesis with that of the statement above only when its own closing
# parenthesis would reach that column.
#
# This script reports, and with "-f" corrects, through "linter_parentheses.awk",
# every "return" that carries more padding than the rule asks for. A missing
# padding is reported with a "?" and left alone, as supplying it is a matter of
# judgement.
#
# Usage: linter_parentheses.sh [-f] [directory ...]
#          -f : correct the files, instead of only reporting

. "`dirname \"$0\"`/linter_common.sh"

lntchk="$lntdir/linter_parentheses.awk"

if test ! -f "$lntchk" ; then
  echo "linter_parentheses.sh: cannot find \"$lntchk\"" >&2
  exit 1
fi
lntawkchk "$lntchk"

lntnbr=0                                          # Reported
lntmis=0                                          # Among them, those left to a human

for lntnam in `lntfiles "$@"` ; do
  case "$lntnam" in
    *.h) continue ;;                              # No "return" to pad in a header
  esac

  awk -f "$lntchk" -v check=1 "$lntnam" > "$lnttmp" 2> "$lnttmp.err"
  if test $? -gt 1 ; then
    echo "linter_parentheses.sh: awk failed on \"$lntnam\":" >&2
    cat "$lnttmp.err" >&2
    exit 1
  fi
  if test -s "$lnttmp.err" ; then                 # Paddings left for a human to settle
    cat "$lnttmp.err" >&2
    lntmis=`expr $lntmis + \`grep -c . < "$lnttmp.err"\``
  fi

  lntcnt=`grep -c . < "$lnttmp"`
  test "$lntcnt" -eq 0 && continue
  lntnbr=`expr $lntnbr + $lntcnt`

  if test -n "$lntfix" ; then
    awk -f "$lntchk" "$lntnam" > "$lnttmp" 2> /dev/null &&
    cat "$lnttmp" > "$lntnam"                     # By copy, so as to keep the file mode
    echo "$lntcnt	$lntnam"
  else
    cat "$lnttmp"
  fi
done

lntdone "$lntnbr" "over-padded return statement(s)" "$lntmis" "return statement(s) lacking a padding, left to you"
