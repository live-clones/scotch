# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# Scotch style: the header cartouche holds one "from :" and one "to :" date per
# version, and the "Copyright" line, which is the very first line of the file,
# holds the years in which the file was worked on.
#
# When work on a version starts, a "from :" and a "to :" date are written. Every
# time the file is touched for that version, the "to :" date is moved up and the
# year of the day is put in the copyright line. So the span of a version need not
# have all of its years in the copyright line, the file not being touched every
# year, but every year of the copyright line has to belong to some span. Merging
# the copyright lines of two branches preserves that, since the spans are merged
# along with them, and so the rule always holds.
#
# The spans themselves are not in chronological order, work on a version often
# starting before work on the version before it ends, which is why they are taken
# as a set of intervals and not as a sequence.
#
# This script therefore checks that:
#
# - every year of the copyright line belongs to the span of some version;
# - the year of the "from :" date and the year of the "to :" date of every version
#   block are in the copyright line, each of the two dating a touch of the file by
#   definition, whatever the years in between do;
# - the years of the copyright line ascend strictly, the bounds of a range
#   counting as two years of their own;
# - no year of the copyright line is later than the year of the day;
# - every date of the cartouche parses, its month being one of the twelve names
#   in lower case and its day belonging to that month;
# - no date of the cartouche is later than the date of the day;
# - every "from :" is closed by a "to :", and no "to :" stands without one, a
#   version block being made of the two.
#
# Only the second of those is corrected, by putting the years in the list, they
# being touches by definition. The others are the sign of a mistake that only a
# human can settle, since either a year does not belong in the notice or a date was
# never written, and nothing in the file says which.
#
# With "purge" set, the first is corrected as well, by taking out of the list the
# years that no version block covers. That takes the spans to be the authoritative
# record, which they are once the cartouche itself is sound, and it is the way to
# be rid of the years that came of copying a banner from another file when this one
# was created. It is never done unless asked for, a year of a notice being a
# statement about copyright and not about style.
#
# A purge is refused on a file whose cartouche has a fault of its own, a date that
# does not parse or a version block missing one of its two dates: the spans are then
# incomplete, so years that are in truth covered would look as though they were not.
# Such a file is reported and left as it stands, for the cartouche to be settled
# first.
#
# This script is run by "linter_copyright.sh", which see. It expects "today", the
# date of the day as "YYYYMMDD", or as "YYYY" to stand for the end of that year.
# A file whose first line does not hold a "Copyright" notice is left aside, as a
# few interface files carry none on purpose.
#
# With "check" set, it reports on the standard output, as "file:1<TAB>years to put
# in<TAB>years to take out<TAB>list as it is<TAB>list once both are done". Else, it
# writes the corrected file on the standard output.

function yearlist(str, tab,  n, k, nbr, seg, sub1, val, y) { # Years of a list such as "2004,2010-2012,2023"
  delete tab
  val = 0                                         # Number of years put in "tab"
  nbr = split (str, sub1, ",")
  for (n = 1; n <= nbr; n ++) {
    if (sub1[n] == "")                            # A trailing comma before the holders
      continue
    k = split (sub1[n], seg, "-")                 # A range stands for all of its years
    for (y = seg[1] + 0; y <= (seg[k] + 0); y ++)
      tab[++ val] = y
  }
  return (val)
}

function yearbnds(str, tab,  n, k, nbr, seg, sub1, val) { # Bounds alone, to check the ascent
  delete tab
  val = 0
  nbr = split (str, sub1, ",")
  for (n = 1; n <= nbr; n ++) {
    if (sub1[n] == "")
      continue
    k = split (sub1[n], seg, "-")
    tab[++ val] = seg[1] + 0
    if (k > 1)
      tab[++ val] = seg[k] + 0
  }
  return (val)
}

function yearsort(set, tab,  n, k, val, y) {      # Years of a set, in ascending order
  delete tab
  val = 0
  for (y in set)
    tab[++ val] = y + 0
  for (n = 2; n <= val; n ++) {                   # An insertion sort, the lists being tiny
    y = tab[n]
    for (k = n - 1; (k >= 1) && (tab[k] > y); k --)
      tab[k + 1] = tab[k]
    tab[k + 1] = y
  }
  return (val)
}

function yearshow(tab, nbr,  n, k, str) {         # Ascending years as Scotch writes them
  str = ""                                        # A run of three years or more is a range,
  for (n = 1; n <= nbr; n = k + 1) {              # a run of one or two is written out
    for (k = n; (k < nbr) && (tab[k + 1] == (tab[k] + 1)); k ++)
      ;
    if (str != "")
      str = str ","
    if ((k - n) >= 2)
      str = str tab[n] "-" tab[k]
    else if (k > n)
      str = str tab[n] "," tab[k]
    else
      str = str tab[n]
  }
  return (str)
}

function daymax(mon, year) {                      # Last day of a month, leap years included
  if (mon != 2)
    return ((mon == 4) || (mon == 6) || (mon == 9) || (mon == 11) ? 30 : 31)
  return ((((year % 4) == 0) && (((year % 100) != 0) || ((year % 400) == 0))) ? 29 : 28)
}

function spancover(frm, too,  y) {                # Mark the years that a version block spans
  if (too < frm) {                                # A block that reads backwards is taken by
    y = frm; frm = too; too = y                   # its bounds, whichever way round they are
  }
  for (y = frm; y <= too; y ++)
    covset[y] = 1
}

BEGIN {
  skipval = 0                                     # No "Copyright" line seen yet
  spnfrm  = 0                                     # No version block open
  spnlin  = 0
  badval  = 0                                     # Nothing yet makes the spans unreliable

  if (length (today) == 4)                        # A year alone stands for its last day
    today = today "1231"
  todayyear = substr (today, 1, 4) + 0

  nbr = split ("jan feb mar apr may jun jul aug sep oct nov dec", montab, " ")
  for (n = 1; n <= nbr; n ++)
    monnum[montab[n]] = n
}

(NR == 1) && (match ($0, /^[\/!]\* Copyright [0-9,\-]+/) > 0) {
  cpyraw  = substr ($0, 14, RLENGTH - 13)         # Year list, right after "Copyright "
  cpylist = cpyraw
  sub (/[,\-]+$/, "", cpylist)                    # Some lines hold a comma before the holders
  cpyline = $0                                    # Held back, as it may have to be rewritten

  cpynbr = yearlist(cpylist, cpytab)
  for (n = 1; n <= cpynbr; n ++) {
    cpyset[cpytab[n]] = 1
    if (cpytab[n] > todayyear)
      printf "? %s:1 copyright year %d is later than this year\n", \
             FILENAME, cpytab[n] > "/dev/stderr"
  }

  nbr = yearbnds(cpylist, bndtab)                 # Only the bounds say how the list is written
  for (n = 2; n <= nbr; n ++) {
    if (bndtab[n] <= bndtab[n - 1]) {
      printf "? %s:1 copyright years do not ascend: \"%s\"\n", \
             FILENAME, cpylist > "/dev/stderr"
      break                                       # Once said is enough for the whole list
    }
  }
  next
}

NR == 1 {                                         # A file that carries no notice
  skipval = 1
}

{
  if ((skipval == 0) &&                           # Only a line of the cartouche holds a date
      ($0 ~ /^[\/!]\*/) &&
      (match ($0, /(from|to)  *:  *[0-9]+ +[A-Za-z]+ +[0-9][0-9][0-9][0-9]/) > 0)) {
    datstr = substr ($0, RSTART, RLENGTH)
    split (datstr, dattab, /[ \t:]+/)             # "from" or "to", then day, month, year
    datknd = dattab[1]
    datday = dattab[2] + 0
    datmon = dattab[3]
    datyea = dattab[4] + 0
    datval = 0                                    # Zero until the date is known to be sound

    if (!(datmon in monnum))
      { printf "? %s:%d cartouche date \"%s\" has an unknown month name\n", \
               FILENAME, NR, datstr > "/dev/stderr" ; badval = 1 }
    else if ((datday < 1) || (datday > daymax(monnum[datmon], datyea)))
      { printf "? %s:%d cartouche date \"%s\" has an impossible day\n", \
               FILENAME, NR, datstr > "/dev/stderr" ; badval = 1 }
    else {
      datval = sprintf ("%04d%02d%02d", datyea, monnum[datmon], datday) + 0
      if (datval > (today + 0)) {
        printf "? %s:%d cartouche date \"%s\" is later than today\n", \
               FILENAME, NR, datstr > "/dev/stderr"
        datval = 0
        badval = 1
      }
    }

    if (datknd == "from") {                       # Open a version block
      if (spnlin != 0)
        { printf "? %s:%d cartouche holds a \"from :\" while the one of line %d is still open\n", \
                 FILENAME, NR, spnlin > "/dev/stderr" ; badval = 1 }
      spnfrm = (datval != 0) ? datyea : 0
      spnlin = NR
    }
    else {                                        # Close the version block
      if (spnlin == 0)
        { printf "? %s:%d cartouche holds a \"to :\" that no \"from :\" opens\n", \
                 FILENAME, NR > "/dev/stderr" ; badval = 1 }
      else if ((spnfrm != 0) && (datval != 0)) {
        spancover(spnfrm, datyea)
        endset[spnfrm] = 1                        # Both bounds of a block date a touch of the
        endset[datyea] = 1                        # file, so both belong to the copyright line
      }
      spnfrm = 0
      spnlin = 0
    }
  }
  if (check == "")
    line[NR] = $0
}

END {
  if (skipval != 0) {                             # Nothing to do with such a file
    if (check == "")
      for (n = 1; n <= NR; n ++)
        print line[n]
    exit
  }

  if (spnlin != 0)
    { printf "? %s:%d cartouche holds a \"from :\" that no \"to :\" closes\n", \
             FILENAME, spnlin > "/dev/stderr" ; badval = 1 }

  for (y in cpyset) {                             # A year that belongs to no version block
    if (!((y + 0) in covset))
      outset[y + 0] = 1
  }
  outnbr = yearsort(outset, outtab)
  outstr = (outnbr > 0) ? yearshow(outtab, outnbr) : ""

  if (outnbr > 0) {
    if (purge == "")                              # Left alone, as only a human can settle it
      printf "? %s:1 copyright year(s) %s belong to no version block of the cartouche\n", \
             FILENAME, outstr > "/dev/stderr"
    else if (badval != 0) {                       # The spans cannot be trusted, so neither can
      printf "? %s:1 copyright year(s) %s belong to no version block, and are kept:\n", \
             FILENAME, outstr > "/dev/stderr"
      printf "? %s:1 cartouche has a fault above, which makes its spans unreliable\n", \
             FILENAME > "/dev/stderr"
      outnbr = 0                                  # So that nothing is taken out below
      outstr = ""
    }
    else {                                        # Taken out, the spans being authoritative
      for (n = 1; n <= outnbr; n ++)
        delete cpyset[outtab[n]]
    }
  }

  for (y in endset) {                             # A bound of a block that the notice lacks
    if (!((y + 0) in cpyset))
      missset[y + 0] = 1
  }
  missnbr = yearsort(missset, misstab)
  missstr = (missnbr > 0) ? yearshow(misstab, missnbr) : ""
  for (n = 1; n <= missnbr; n ++)                 # Those years are touches, so they are put in
    cpyset[misstab[n]] = 1

  if ((missnbr > 0) || (outnbr > 0)) {
    newnbr = yearsort(cpyset, newtab)
    newstr = (newnbr > 0) ? yearshow(newtab, newnbr) : cpylist
    if (check != "")
      printf "%s:1\t%s\t%s\t%s\t%s\n", FILENAME, missstr, outstr, cpylist, newstr
    else
      cpyline = substr (cpyline, 1, 13) newstr substr (cpyline, 14 + length (cpyraw))
  }

  if (check == "") {
    print cpyline
    for (n = 2; n <= NR; n ++)
      print line[n]
  }
}
