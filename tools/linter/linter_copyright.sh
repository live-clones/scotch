#! /bin/sh
# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# Scotch style: the header cartouche holds one "from :" and one "to :" date per
# version, and the "Copyright" line, on the very first line of the file, holds the
# years in which the file was worked on.
#
# Every time the file is touched for a version, the "to :" date of that version is
# moved up and the year of the day is put in the copyright line. So the span of a
# version need not have all of its years in the copyright line, the file not being
# touched every year, but every year of the copyright line has to belong to some
# span. The spans themselves are not in chronological order, work on a version
# often starting before work on the version before it ends.
#
# By definition, though, the "from :" year and the "to :" year of a block each
# date a touch of the file, whatever the years in between do, so those two always
# belong in the copyright line.
#
# This script checks that rule and the ones that go with it, through
# "linter_copyright.awk", and reports:
#
# - a copyright year that belongs to no version block;
# - a copyright year later than the year of the day, or a list that does not
#   ascend strictly;
# - a cartouche date that does not parse, or that is later than the date of the
#   day;
# - a "from :" that no "to :" closes, or a "to :" that no "from :" opens.
#
# All of those are reported with a "?" and left to a human, since either a year
# does not belong in the notice or a date was never written, and nothing in the
# file says which.
#
# The one thing it corrects, with "-f", is a "from :" or "to :" year missing from
# the copyright line, which is a touch of the file that was never recorded there,
# most often by a contributor who moved the "to :" date up and stopped. Such a
# year is a touch by definition, so putting it in is sound, and the script prints
# the line to write, ranges and all.
#
# With "-x" it also takes out of the list the years that no version block covers,
# the spans being the authoritative record of when the file was worked on. That is
# the way to be rid of the years that came of copying a banner from another file
# when this one was created, and it is meant to be run once over a sub-tree rather
# than as part of a routine pass, which is why it needs asking for. A run without
# "-f" says what it would take out.
#
# A purge is refused on a file whose cartouche has a fault of its own, since the
# spans are then incomplete and a year that is in truth covered would look as
# though it were not. Settle the cartouche first, then purge.
#
# Usage: linter_copyright.sh [-f] [-m date] [directory ...]
#          -f      : correct the files, instead of only reporting
#          -m date : the date of the day, as "YYYYMMDD", or as "YYYY" to stand
#                    for the end of that year; today by default

lntopts='[-f] [-m date] [-x] [directory ...]'  # Argument list, for \"-h\"

. "`dirname \"$0\"`/linter_common.sh"

lntday="${lntmopt:-`date +%Y%m%d`}"               # Here, "-m" gives the date of the day
lntprg="$lntxopt"                                 # Here, "-x" purges the uncovered years
lntawk="$lntdir/linter_copyright.awk"

if test ! -f "$lntawk" ; then
  echo "linter_copyright.sh: cannot find \"$lntawk\"" >&2
  exit 1
fi
lntawkchk "$lntawk"

lntnbr=0
lntbad=0                                          # Files left for a human to settle

for lntnam in `lntfiles "$@"` ; do
  awk -f "$lntawk" -v today="$lntday" -v purge="$lntprg" -v check=1 "$lntnam" > "$lnttmp" 2> "$lnttmp.err"
  if test $? -gt 1 ; then
    echo "linter_copyright.sh: awk failed on \"$lntnam\":" >&2
    cat "$lnttmp.err" >&2
    exit 1
  fi
  if test -s "$lnttmp.err" ; then                 # Files left for a human to settle
    cat "$lnttmp.err" >&2
    lntbad=`expr $lntbad + 1`
  fi

  test -s "$lnttmp" || continue
  lntnbr=`expr $lntnbr + 1`

  if test -n "$lntfix" ; then
    awk -f "$lntawk" -v today="$lntday" -v purge="$lntprg" "$lntnam" > "$lnttmp.new" 2> /dev/null &&
    cat "$lnttmp.new" > "$lntnam"
    awk -F'	' '{ printf "%s\twas \"%s\", now \"%s\"\n", $1, $3, $4 }' < "$lnttmp"
  else
    awk -F'	' '{
      if ($2 != "")
        printf "%s\tthe cartouche dates a touch in %s, which the copyright line lacks\n", $1, $2
      if ($3 != "")
        printf "%s\tno version block covers %s, which the copyright line holds\n", $1, $3
      printf "%s\t  /* Copyright %s\n", $1, $5
    }' < "$lnttmp"
  fi
done

lntdone "$lntnbr" "copyright line(s) short of a year the cartouche dates" "$lntbad" "file(s) whose dates only a human can settle"
