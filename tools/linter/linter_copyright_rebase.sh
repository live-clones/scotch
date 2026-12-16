#! /bin/sh
# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# This script applies the copyright pass to the ".c" and ".h" files of the commit
# that is checked out, and amends that commit with the outcome. It is meant to be
# given to "git rebase --exec", so as to put the whole history of a branch in the
# shape that the linter gives, one commit at a time. Rebasing a branch whose
# copyright lines were never settled upon one where they were takes two steps:
#
#   git rebase --exec '/path/to/linter_copyright_rebase.sh -x' \
#              `git merge-base main topic` topic      # Settle "topic" on its own base
#   git rebase --exec '/path/to/linter_copyright_rebase.sh -x' main
#
# The first rewrites "topic" upon the base it already sits on, so nothing can
# conflict, and leaves every commit of it with the copyright line that its own
# cartouche calls for. The second then has nothing left to merge on those lines but
# the cartouche dates that genuinely differ, which is the point: the copyright line
# is computed from the cartouche, so two branches that compute it the same way
# agree on it. Where one is left, the cartouche itself merges cleanly and only the
# copyright line collides: settle it either way, as the "--exec" of the second step
# computes it afresh from the merged cartouche once the rebase goes on.
#
# THE PATH HAS TO BE AN ABSOLUTE ONE, naming a copy of the linter that lives
# outside the branch being rebased. A path such as "tools/linter/..." is read
# against the working tree of each commit as it is replayed, where the script is
# whatever that commit held, or nothing at all: a rebase that reaches the commit
# before the linter was added stops at once with "not found".
#
# Only the files of the commit are passed to the pass, so a commit is amended with
# the lines of its own files and of no others.
#
# The script always ends well, so that a rebase is never stopped by it. What the
# pass leaves to a human is printed, and the commit is amended all the same, that
# being the lesser evil in the middle of a rebase: the linter says the same thing
# again on the next ordinary run.
#
# Usage: linter_copyright_rebase.sh [-x] [-m date]
#          -x      : passed on to "linter_copyright.sh", which see
#          -m date : passed on to "linter_copyright.sh", which see

lntopts='[-x] [-m date]'  # Argument list, for \"-h\"

. "`dirname \"$0\"`/linter_common.sh"

lntarg=""                                         # What to pass on to the copyright pass
test -n "$lntxopt" && lntarg="$lntarg -x"
test -n "$lntmopt" && lntarg="$lntarg -m $lntmopt"

git rev-parse --git-dir > /dev/null 2>&1 || {
  echo "linter_copyright_rebase.sh: not in a git repository" >&2
  exit 1 ; }

lnttop=`git rev-parse --show-toplevel` || exit 1
if test -z "$lnttop" ; then
  echo "linter_copyright_rebase.sh: cannot find the root of the repository" >&2
  exit 1
fi

# The files of the commit that is checked out. A merge commit has no single list
# of its own, so it is left alone. A file that the commit deletes is left out, as
# there is nothing left to lint.

if test -n "`git -C \"$lnttop\" rev-list --no-walk --merges HEAD`" ; then
  echo "linter_copyright_rebase.sh: `git -C \"$lnttop\" rev-parse --short HEAD` is a merge, left alone"
  exit 0
fi

lntlst=""
for lntnam in `git -C "$lnttop" show --no-commit-id --name-only --format= HEAD |
               grep '\.[ch]$' | grep -v '/last_resort/' | sort -u` ; do
  test -f "$lnttop/$lntnam" || continue           # A file that the commit deletes
  lntlst="$lntlst $lnttop/$lntnam"
done

if test -z "`echo $lntlst`" ; then
  echo "linter_copyright_rebase.sh: `git -C \"$lnttop\" rev-parse --short HEAD` holds no C file"
  exit 0
fi

"$lntdir/linter_copyright.sh" -f $lntarg $lntlst  # Its own reports go through as they are

if test -n "`git -C \"$lnttop\" status --porcelain -- $lntlst`" ; then
  git -C "$lnttop" commit -q --amend --no-edit -- $lntlst ||
  echo "linter_copyright_rebase.sh: could not amend `git -C \"$lnttop\" rev-parse --short HEAD`" >&2
fi

exit 0                                            # Never stop a rebase
