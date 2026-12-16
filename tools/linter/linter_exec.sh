#! /bin/sh
# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# This script applies all of the linter passes, with "-f", to the ".c" and ".h"
# files of the commit that is checked out, and amends that commit with the
# outcome. It is meant to be given to "git rebase --exec", so that no commit of a
# branch is left infringing the style, each commit being amended with its own
# corrections:
#
#   git rebase --empty=drop --no-keep-empty --exec '/path/to/linter_exec.sh' <base>
#
# The two options purge the branch of the commits that hold nothing any more once
# their parent has been linted, such as an old "Style fix", and of those that were
# empty to begin with; see "Linting a whole branch" in "README.txt".
#
# THE PATH HAS TO BE AN ABSOLUTE ONE, naming a copy of the linter that lives
# outside the branch being rebased. A path such as "tools/linter/..." is read
# against the working tree of each commit as it is replayed, where the script is
# whatever that commit held, or nothing at all: a rebase that reaches the commit
# before the linter was added stops at once with "not found".
#
# Only the files of the commit are linted, so that a commit does not swallow the
# corrections of the whole tree. A file that the commit deletes is left out, as
# there is nothing left to lint.
#
# The commit is amended whatever the passes leave to a human, so that a rebase is
# not stopped by such a report: what is left is printed, and the linter says the
# same thing again on the next ordinary run. Only a failure of the amendment
# itself stops the rebase.
#
# This rewrites history, so it is for a branch that has not been pushed, or else
# one to be force-pushed afterwards.
#
# Usage: linter_exec.sh
#          (no argument; to be run by "git rebase --exec")

lntopts='(no argument)'  # Argument list, for \"-h\"

. "`dirname \"$0\"`/linter_common.sh"

if test $# -ne 0 ; then
  echo "linter_exec.sh: no argument expected" >&2
  exit 1
fi

git rev-parse --git-dir > /dev/null 2>&1 || {
  echo "linter_exec.sh: not in a git repository" >&2
  exit 1 ; }

lnttop=`git rev-parse --show-toplevel` || exit 1
if test -z "$lnttop" ; then
  echo "linter_exec.sh: cannot find the root of the repository" >&2
  exit 1
fi

lntlst=""                                         # Files of the commit that is checked out
for lntnam in `git -C "$lnttop" diff-tree --no-commit-id --name-only -r HEAD |
               grep '\.[ch]$' | sort -u` ; do
  test -f "$lnttop/$lntnam" || continue           # A file that the commit deletes
  lntlst="$lntlst $lnttop/$lntnam"
done

test -z "$lntlst" || "$lntdir/linter.sh" -f $lntlst # What is left to a human is printed

git -C "$lnttop" commit -q -a --amend --no-edit --allow-empty
