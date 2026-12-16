Scotch style linter
===================

The scripts of this directory check, and where possible correct, the rules of
the Scotch coding style that can be decided mechanically. Those rules are laid
down in the "Coding style and rules" chapter of the maintenance manual, in
"doc/src/maint/m_n.tex".

They are meant to be used while working, before committing, so that a
contributor corrects their own code as they go. Only "linter_commit.sh" ever
commits anything, and only when it is called on purpose.


Usage
-----

By default, a script only reports, and returns a non-zero status when something
is reported, so that it can serve as a continuous integration check:

  tools/linter/linter.sh || exit 1

With "-f", it corrects the files instead:

  tools/linter/linter.sh -f

Then, once the corrections have been looked at:

  tools/linter/linter_commit.sh -f -m "Style fix"

With no argument, the scripts work upon the "src" sub-tree of the distribution,
whatever the current directory. Directories can also be given as arguments, so
as to check only what has just been modified:

  tools/linter/linter.sh src/libscotch

Single files can be given as well, which is what makes it possible to lint the
files of a commit, and only those; see "Linting a whole branch" below.

With "-f", the status tells whether anything is left over: it is zero once all
of the reports have been corrected, and non-zero only when a report has been
left to a human, as described below. A reporting run, without "-f", returns a
non-zero status as soon as something is reported.


Scope
-----

Only ".c" and ".h" files are considered by the rules of the C code. The build
files, that is, the Makefiles, including the "Make.inc" templates, and the CMake
files, are only checked by "linter_build.sh", for their trailing blanks and, in
the CMake files, for their tabulations; those of the Makefiles are left alone,
since they are part of their syntax. The ".y" and ".l" grammar files are left
aside, until the rules that suit them have been settled. The
generated parser files are skipped, be they the shipped ones of
"libscotch/last_resort" or the ones that a build leaves in "libscotch" itself.


The scripts
-----------

linter.sh               Run all of the linters below, in the order in which they
                        have to be applied.

linter_tabs.sh          Replace tabulations by blanks, up to the next multiple
                        of eight columns, which is what an editor shows by
                        default and therefore preserves the layout of the line.
                        Replacing each tabulation by eight blanks instead would
                        shift the text.

linter_spaces.sh        Remove the blanks that precede the end of a line.

linter_build.sh         Remove the blanks that precede the end of a line in the
                        build files, that is, in the Makefiles, including the
                        "Make.inc" templates, and in the CMake files
                        ("CMakeLists.txt", "*.cmake" and "*.cmake.in"), and
                        replace the tabulations of the CMake files as
                        "linter_tabs.sh" does. The tabulations of the Makefiles
                        are part of their syntax, and are left alone. As build
                        files are found all over the distribution, the whole
                        distribution is looked at when no argument is given.

linter_indent.sh        Check that a line which starts a statement is indented
                        by an even number of blanks, every nesting level adding
                        two of them. Only a line whose first non-blank character
                        is that of a name is considered, and only when the
                        statement above it is finished, that is, when every
                        parenthesis opened above is closed and the code above
                        ends with one of ";{}:". The clauses of a "for" header
                        and the arguments of a call, which are aligned by hand on
                        any column at all, are left alone. Reports only, and
                        takes no "-f": the rule bears on the parity of the column,
                        not on its value, so only the nesting level of the
                        enclosing blocks says whether a line is to move one column
                        to the left or one to the right.

linter_indent.awk       The checker. Reports "file:line<TAB>column".

linter_parentheses.sh   Check the padding of the "return" statements, and
                        correct the over-padded ones, by removing the blanks
                        in excess. The statement that a "return" aligns with is
                        the one that belongs to the same paragraph: a blank line
                        starts a new paragraph and a change of indentation a new
                        block, so either breaks the alignment, while preprocessor
                        directives are transparent, the code below a "#else" or a
                        "#endif" carrying on the paragraph above it.

                        A line that aligns with nothing itself is transparent as
                        well, and two shapes are. One whose first opening
                        parenthesis is preceded by something other than the
                        characters of a name, that is, by something outside
                        "[A-Za-z0-9_]" and blanks, as in "tab[(*ptr) ++] = val;"
                        or "foo[bar (baz)] = 42;", where the call is a genuine one
                        but is not what the line opens with. And one whose first
                        opening parenthesis is not closed by a parenthesis that a
                        semicolon follows, the call being only a part of a larger
                        expression, as in "foo (ptr)->fld = bar (1);". Neither has
                        an opening parenthesis for a "return" to align with, so
                        neither breaks an alignment: the search carries on above
                        them. Parentheses within a string or a character literal
                        are characters and nothing more, so they are not counted
                        when looking for the one that closes a call.
linter_parentheses.awk  The checker and the corrector. Also takes "-v check=1"
                        to report instead of correcting.

linter_comment_begin.sh        Move to its proper column, which is 50 or one character
                        after longer code, every code line comment that does not
                        start at it, in either direction and however far out it
                        is. Takes "-m column" so as to set the column before
                        which a comment that follows the code after a single
                        blank is held to be glued to it.
linter_comment_begin.awk       The mover. Also takes "-v check=1" to report instead of
                        correcting, and "-v cmtcol=N" to change the proper
                        column.

linter_comment_end.sh       Check, and correct, the alignment of the terminators of
                        the blocks of touching code line comments. Takes
                        "-m column" so as to leave the widest blocks aside and
                        review them separately.
linter_comment_end.awk      The aligner. Also takes "-v check=1" to report instead
                        of correcting, and "-v only=L" to treat only the block
                        that contains line L.

linter_backslash.sh     Check, and correct, the alignment of the trailing
                        backslashes of a continuation block, that is, of a
                        maximal run of consecutive lines that all end with a
                        backslash. A block is widened, never narrowed, since
                        several blocks that follow one another are often widened
                        by hand so as to share a column.
linter_backslash.awk    The aligner. Also takes "-v check=1" to report instead
                        of correcting.

linter_copyright.sh     Check the "Copyright" line, on the very first line of
                        the file, against the "from :" and "to :" dates of the
                        header cartouche.

                        Every time the file is touched for a version, the "to :"
                        date of that version is moved up and the year of the day
                        is put in the copyright line. So the span of a version
                        need not hold all of its years in the copyright line,
                        the file not being touched every year, but every year of
                        the copyright line has to belong to some span, and the
                        two bounds of every span, which each date a touch by
                        definition, have to be in the copyright line. The spans
                        themselves are not in chronological order, work on a
                        version often starting before work on the version before
                        it ends, so they are taken as a set of intervals and not
                        as a sequence.

                        The script reports, and leaves to a human with a "?": a
                        copyright year belonging to no version block; a year
                        later than the year of the day; a list that does not
                        ascend strictly, the bounds of a range counting as two
                        years of their own; a cartouche date that does not
                        parse, its month having to be one of the twelve names in
                        lower case and its day having to belong to that month; a
                        cartouche date later than the date of the day; a
                        "from :" that no "to :" closes; and a "to :" that no
                        "from :" opens.

                        The one thing it corrects, with "-f", is a "from :" or
                        "to :" year missing from the copyright line, which is a
                        touch of the file that was never recorded there, most
                        often by a contributor who moved the "to :" date up and
                        stopped. Such a year is a touch by definition, so putting
                        it in is sound. It prints the line to write, ranges and
                        all.

                        With "-x" it also takes out of the list the years that no
                        version block covers, the spans being the authoritative
                        record of when the file was worked on. That is the way to
                        be rid of the years that came of copying a banner from
                        another file when this one was created, and it is meant to
                        be run once over a sub-tree rather than as part of a
                        routine pass, which is why it needs asking for. A run
                        without "-f" says what it would take out.

                        A purge is refused on a file whose cartouche has a fault
                        of its own, a date that does not parse or a version block
                        missing one of its two dates: the spans are then
                        incomplete, so a year that is in truth covered would look
                        as though it were not, and a sound year would be taken
                        out. Such a file is reported and left as it stands.
                        Settle the cartouches first, then purge.

                        Takes "-m date" to set the date of the day, as "YYYYMMDD"
                        or as "YYYY" for the end of that year; today by default.
linter_copyright.awk    The checker and the corrector. Also takes "-v check=1"
                        to report instead of correcting, and "-v today=D" for
                        the same purpose as "-m".

linter_symbol.sh        Report the names that a built library exports and that no
                        renaming prefix of "module.h" protects. Reads "lib*.a"
                        files, and not the sources, so it has nothing to report
                        until the libraries have been built.

                        Where it looks is settled, in this order, by:
                        SCOTCH_LINTER_LIBDIR, when set and not empty, naming one
                        directory and nothing else; the directories given as
                        arguments; and failing both, "lib", then "../lib", then
                        the "lib" of the distribution the scripts themselves
                        belong to, worked out from where they live rather than
                        from the current directory. The first two of those cover
                        a run from the root of the distribution and a run from
                        "src"; the third covers a run from anywhere else,
                        "tools/linter" included, which is where one naturally is
                        when calling the scripts by hand.
                        Each is searched through, so one directory covers a tree
                        holding several libraries, which is why the variable
                        names one and not a list.

                        The variable exists because the arguments of "linter.sh"
                        are source directories, leaving no way to name the
                        library directory among them:

                          SCOTCH_LINTER_LIBDIR=build/lib linter.sh src

                        A directory named in the variable that does not exist, or
                        that holds no library, is a mistake and fails rather than
                        being passed over: having said where to look, one is told
                        when there is nothing there. Finding nothing without the
                        variable is not a failure, the libraries simply not having
                        been built yet. For each name
                        it prints the line to write in "module.h", padded as the
                        647 lines already there are. Corrects nothing: only a
                        human knows which section of "module.h" a name belongs
                        to, those sections being ordered by file and then
                        alphabetically. "-f" is accepted and ignored.
linter_symbol.awk       The filter over the output of "nm".

linter_common.sh        Definitions shared by the above. Not a script of its own.

They have to run in that order. Tabulations and trailing blanks come first,
since they make every column computation meaningless. The start column of the
comments comes after the parentheses, which shift a trailing comment to the left
along with the padding that they remove, and before the terminators, which are
aligned once the comments start where they should. The backslashes come after
both, since a continuation line may end with a comment that they have just
moved. The copyright notice has nothing to do with the columns, and is checked
second to last. The exported names come last, and are read from the built
libraries rather than from the sources.

linter_commit.sh        Commit the files that the above have modified, one
                        commit per file. It is deliberately not called by
                        "linter.sh", so that the corrections can be reviewed in
                        between. Takes "-m message" for the commit message,
                        "Style fix" by default, and "-f" to do the committing, a
                        run without it listing what would be committed.

                        As a safety net, a file is only committed when the change
                        it carries is exactly the change that the linter makes:
                        the version held in the last commit is linted in a
                        scratch directory, and committed only if the outcome is
                        the file as it now stands. Work in progress therefore
                        cannot be swept into a style commit, whatever rule the
                        correction comes from.

                        A change that a human settled, such as a mistyped
                        cartouche date or a comment the linter leaves alone, is
                        not a change that the linter makes, so such a file is
                        reported and left alone. "-a" commits it all the same,
                        the safety net being then the reading of the diff.

                        Paths are taken relative to the directory the script is
                        run from, as git takes them, and the files are named
                        relative to the root of the repository, so the script
                        works from anywhere in it.

                        The repository may hold work in progress, staged or not.
                        Each file is committed by its own path, so that what is
                        staged for the other ones stays staged and uncommitted.

linter_copyright_rebase.sh
                        Apply the copyright pass to the ".c" and ".h" files of the
                        commit that is checked out, and amend that commit with the
                        outcome. Meant to be given to "git rebase --exec", so as to
                        put the whole history of a branch in the shape the linter
                        gives, one commit at a time. Takes "-x" and "-m date", both
                        passed on to "linter_copyright.sh".

                        Rebasing a branch whose copyright lines were never settled
                        upon one where they were takes two steps:

                          git rebase --exec '/abs/path/linter_copyright_rebase.sh -x' \
                                     `git merge-base main topic` topic
                          git rebase --exec '/abs/path/linter_copyright_rebase.sh -x' main

                        The first rewrites "topic" upon the base it already sits
                        on, so nothing can conflict, and leaves every commit of it
                        with the copyright line that its own cartouche calls for.
                        The second then has nothing left to merge on those lines
                        but the cartouche dates that genuinely differ, the
                        copyright line being computed from the cartouche. Where a
                        conflict is left, the cartouche merges cleanly and only the
                        copyright line collides: settle it either way, the "--exec"
                        computing it afresh from the merged cartouche.

                        The path has to be an absolute one, naming a copy of the
                        linter outside the branch being rebased. A path such as
                        "tools/linter/..." is read against the working tree of each
                        commit as it is replayed, where the script is whatever that
                        commit held, or nothing at all, and the rebase stops with
                        "not found".

                        A merge commit, and a commit holding no C file, are left
                        alone. The script always ends well, so that a rebase is
                        never stopped by it; what the pass leaves to a human is
                        printed, and the commit amended all the same.

                        This rewrites history, so it is for a branch that has not
                        been pushed, or else one to be force-pushed afterwards.

linter_exec.sh          Apply all of the passes above, with "-f", to the ".c" and
                        ".h" files of the commit that is checked out, and amend
                        that commit with the outcome. Meant to be given to "git
                        rebase --exec"; see "Linting a whole branch" below. Takes
                        no argument.

                        As for "linter_copyright_rebase.sh", the path has to be an
                        absolute one, naming a copy of the linter outside the
                        branch being rebased.


What is left to a human
-----------------------

Two kinds of report are not corrected, because the correction is a matter of
judgement:

  "? ... lacks a padding of N blank(s)"
                        A "return" that should be padded to align with the
                        statement above. Supplying it may call for the comment
                        of the line to be moved as well.

  "? ... comment glued to the code"
                        A comment that follows the code after a single blank and
                        starts well short of column 50, which denotes a marker or
                        a "TODO" note stuck to the code on purpose. "-m column"
                        sets the column before which a comment is read this way.

                        The block that holds such a comment keeps its
                        terminators as well, which "linter_comment_end.sh" may in
                        turn report.

  "? ... continuation block holds an unterminated string"
                        A line of the block carries an unbalanced double quote,
                        that is, a string literal that spans the line. Padding
                        it would change the string, so the whole block is left
                        untouched. There is none in the current sources.

  "? ... cartouche date \"...\" has an unknown month name"
  "? ... cartouche date \"...\" has an impossible day"
                        The date cannot be read, so it counts for nothing: it
                        neither bounds a version block nor dates a touch. The
                        month is one of "jan" to "dec", in lower case.

  "? ... cartouche date \"...\" is later than today"
  "? ... copyright year N is later than this year"
                        A date that has not happened yet, which is a typing
                        mistake. Such a date counts for nothing either.

  "? ... copyright years do not ascend: \"...\""
                        The year list goes backwards, or repeats a year, or
                        holds a range whose bounds are the wrong way round.

  "? ... copyright year(s) ... belong to no version block of the cartouche"
                        Either the year does not belong in the notice, or a
                        version block was never written, or its dates are wrong.
                        The script cannot know which, and changes nothing.

  "? ... cartouche holds a \"from :\" that no \"to :\" closes"
  "? ... cartouche holds a \"to :\" that no \"from :\" opens"
  "? ... cartouche holds a \"from :\" while the one of line N is still open"
                        A version block is a "from :" and a "to :", in that
                        order. A block missing one of the two leaves a span that
                        cannot be worked out, so the years it should cover are
                        reported as covered by nothing.

  "linter_symbol.sh: no library to read; build them, or name their directory
   in SCOTCH_LINTER_LIBDIR"
                        The last section found no "lib*.a" anywhere it looked.
                        That is not a fault of the code, so it is not a failure;
                        build the libraries, or name their directory in the
                        variable, and run the section again.

  "? ... cartouche year N is not a plausible one"
                        The last "to :" date of the cartouche is before 1990 or
                        after the current year, which is a typing mistake. Such
                        a year is never carried over to the copyright line.


Linting a whole branch
----------------------

So as to leave no commit of a branch infringing the style, the linter can be run
upon every commit of it in turn, each commit being amended with its own
corrections. This is what "linter_exec.sh" does, run as:

  git rebase --empty=drop --no-keep-empty -x /abs/path/linter_exec.sh <base>

where "/abs/path" names a copy of the linter outside the branch being rebased,
for the reason given above for "linter_copyright_rebase.sh".

The two options purge the branch of the commits that hold nothing. A commit that
corrected white space by hand, typically an old "Style fix", holds nothing any
more once its parent has been linted: "--empty=drop" takes care of those. A commit
that was empty to begin with is dropped by "--no-keep-empty". Without them, both
kinds survive as empty commits. Neither option changes the tree that the branch
ends on; only its history is shorter.

A branch can also be purged on its own, without linting anything:

  git rebase --no-ff --no-keep-empty <base>

The "--no-ff" matters: a plain rebase upon a base that the branch already sits on
fast-forwards and does nothing at all.

Only the files that the commit itself touches are linted, so that a commit does
not swallow the corrections of the whole tree. A commit holding a report left to
a human is still amended with what could be corrected, the report being printed
and the rebase going on instead of stopping there; the linter says the same thing
again on the next ordinary run. Only a failure of the amendment itself stops the
rebase.

This rewrites history: it is to be done upon a branch that has not been pushed
yet, or else the branch has to be force-pushed afterwards.


Notes
-----

Only the comments of the "/* text */" and "/*+ text +*/" forms are considered.
Any other form, such as a comment framed with several stars, is left alone,
since its layout is deliberate.

A tabulation inside a string literal would be turned into blanks like any other,
which would change the string. There is none in the current sources, but a new
one would go unnoticed, white space corrections being reviewed with "git diff -w".

The awk scripts call their own functions without a space before the opening
parenthesis, unlike the Scotch style for C, because awk forbids that space for
user-defined functions.

Should a system awk prove unable to run them, the scripts say so and stop,
rather than letting a failure look like a file with nothing to report.
