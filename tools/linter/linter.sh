#! /bin/sh
# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# This script runs all of the Scotch style linters, in the order in which they
# have to be applied, on the ".c" and ".h" files of the "src" sub-tree, or of
# the directories given as arguments. The build files, that is, the Makefiles
# and the CMake files, are checked as well, those of the whole distribution
# when no directory is given.
#
# Its last section reads the built libraries rather than the sources, to see
# whether a name is exported that no renaming prefix protects. It has nothing to
# report until "make scotch ptscotch esmumps ptesmumps" has been run, and says so
# rather than passing in silence.
#
# By default it only reports, and returns a non-zero status when something is
# reported, so that it can be used as a continuous integration check:
#
#   tools/linter/linter.sh || exit 1
#
# It does not commit anything, and does not call "linter_commit.sh", so that the
# corrections can be reviewed before they are committed.
#
# Usage: linter.sh [-f] [-m column] [directory ...]
#          -f        : correct the files, instead of only reporting
#          -m column : passed on to "linter_comment_end.sh"

lntdir=`dirname "$0"`
lntarg=''
lntmax=''

while : ; do
  case "$1" in
    -f) lntarg="$lntarg -f"; shift ;;
    -m) lntmax="-m $2"; shift 2 ;;
    -h) echo "Usage: linter.sh [-f] [-m column] [directory ...]" ; exit 0 ;;
    -*) echo "linter.sh: unknown option \"$1\"" >&2 ; exit 1 ;;
    *)  break ;;
  esac
done

lntsta=0

# Tabulations and trailing blanks come first, as they make the columns of the
# following rules meaningless.

for lntnam in tabs spaces ; do
  echo "--- linter_$lntnam.sh"
  "$lntdir/linter_$lntnam.sh" $lntarg "$@" || lntsta=1
done
# The build files only have their blanks and tabulations to be checked, which
# no other rule depends upon.
echo "--- linter_build.sh"
"$lntdir/linter_build.sh" $lntarg "$@" || lntsta=1

# The indentation is looked at once the tabulations are gone, and reports only,
# as nothing can be corrected automatically.

echo "--- linter_indent.sh"
"$lntdir/linter_indent.sh" "$@" || lntsta=1

echo "--- linter_parentheses.sh"
"$lntdir/linter_parentheses.sh" $lntarg "$@" || lntsta=1

# The start column of the comments comes after the parentheses, which shift a
# trailing comment to the left along with the padding that they remove, and
# before the terminators, which are aligned once the comments start where they
# should.

echo "--- linter_comment_begin.sh"
"$lntdir/linter_comment_begin.sh" $lntarg "$@" || lntsta=1

echo "--- linter_comment_end.sh"
"$lntdir/linter_comment_end.sh" $lntmax $lntarg "$@" || lntsta=1

# The trailing backslashes come last among the column rules, as a continuation
# line may end with a comment, which the two rules above have just moved.

echo "--- linter_backslash.sh"
"$lntdir/linter_backslash.sh" $lntarg "$@" || lntsta=1

# The copyright notice has nothing to do with the columns, and is checked last.

echo "--- linter_copyright.sh"
"$lntdir/linter_copyright.sh" $lntarg "$@" || lntsta=1

# The exported names are read from the built libraries, not from the sources, so
# this last section has nothing to report until "make scotch ptscotch esmumps
# ptesmumps" has been run. It says so rather than passing in silence.

echo "--- linter_symbol.sh"
"$lntdir/linter_symbol.sh" "$@" || lntsta=1

if test "$lntsta" -eq 0 ; then
  echo "linter.sh: the code abides by the rules that the linter knows about"
else
  echo "linter.sh: see the reports above"
fi

exit $lntsta
