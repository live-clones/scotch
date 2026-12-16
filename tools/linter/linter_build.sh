#! /bin/sh
# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# Scotch style: a line of a build file never ends with blanks, and a CMake
# file holds no tabulation.
#
# This script looks at the build files, that is, at the Makefiles, including
# the "Make.inc" templates, and at the CMake files: "CMakeLists.txt",
# "*.cmake" and "*.cmake.in". It removes the blanks that precede the end of a
# line in all of them, and replaces the tabulations of the CMake files by
# blanks, up to the next multiple of eight columns. The tabulations of the
# Makefiles are left alone, since they are part of their syntax.
#
# As build files are found all over the distribution, and not only in the "src"
# sub-tree, the whole distribution is looked at when no argument is given.
#
# Usage: linter_build.sh [-f] [directory ...]
#          -f : correct the files, instead of only reporting

. "`dirname \"$0\"`/linter_common.sh"

lntbld=`cd "$lntdir/../.." 2> /dev/null && pwd`   # Default tree to work upon: the
lntbld="${lntbld:-$lntdir/../..}"                 # whole distribution, as short
lntbld=`echo "$lntbld" | sed "s|^\`pwd\`/||; s|^\`pwd\`$|.|"` # a path as can be

# List the build files to work upon, from the directories or files given as
# arguments, or from the whole distribution when none is given. The ".git"
# directory, if any, is skipped.

lntbldfiles ()
{
  if test $# -eq 0 ; then
    set -- "$lntbld"
  fi
  find "$@" -name .git -prune -o \
       -type f \( -name 'Makefile' -o -name 'Makefile.*' -o -name '*.mk' \
                  -o -name 'CMakeLists.txt' -o -name '*.cmake' -o -name '*.cmake.in' \) -print |
  sort
}

lntnbr=0

for lntnam in `lntbldfiles "$@"` ; do
  case "$lntnam" in
    *CMakeLists.txt|*.cmake|*.cmake.in)           # Trailing blanks and tabulations
      lnttab=`grep -c "	" "$lntnam"`
      lntcnt=`grep -c -e "[ 	]$" -e "	" "$lntnam"` ;;
    *)                                            # Trailing blanks only
      lnttab=0
      lntcnt=`grep -c "[ 	]$" "$lntnam"` ;;
  esac
  test "$lntcnt" -eq 0 && continue
  lntnbr=`expr $lntnbr + $lntcnt`
  if test -n "$lntfix" ; then
    if test "$lnttab" -ne 0 ; then
      expand -t 8 "$lntnam" > "$lnttmp" && cat "$lnttmp" > "$lntnam"
    fi
    sed 's/[ 	][ 	]*$//' "$lntnam" > "$lnttmp" && cat "$lnttmp" > "$lntnam"
    echo "$lntcnt	$lntnam"
  else
    grep -n "[ 	]$" "$lntnam" | sed "s|^\([0-9]*\):.*|$lntnam:\1	trailing blank|"
    if test "$lnttab" -ne 0 ; then
      grep -n "	" "$lntnam" | sed "s|^\([0-9]*\):.*|$lntnam:\1	tabulation|"
    fi
  fi
done

lntdone "$lntnbr" "line(s) of build files with a trailing blank or a tabulation"
