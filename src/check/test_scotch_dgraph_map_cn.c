/* Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
**
** This file is part of the Scotch software package for static mapping,
** graph partitioning and sparse matrix ordering.
**
** This software is governed by the CeCILL-C license under French law
** and abiding by the rules of distribution of free software. You can
** use, modify and/or redistribute the software under the terms of the
** CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
** URL: "http://www.cecill.info".
**
** As a counterpart to the access to the source code and rights to copy,
** modify and redistribute granted by the license, users are provided
** only with a limited warranty and the software's author, the holder of
** the economic rights, and the successive licensors have only limited
** liability.
**
** In this respect, the user's attention is drawn to the risks associated
** with loading, using, modifying and/or developing or reproducing the
** software by the user in light of its specific status of free software,
** that may mean that it is complicated to manipulate, and that also
** therefore means that it is reserved for developers and experienced
** professionals having in-depth computer knowledge. Users are therefore
** encouraged to load and test the software's suitability as regards
** their requirements in conditions enabling the security of their
** systems and/or data to be ensured and, more generally, to use and
** operate it in the same conditions as regards security.
**
** The fact that you are presently reading this means that you have had
** knowledge of the CeCILL-C license and that you accept its terms.
*/
/************************************************************/
/**                                                        **/
/**   NAME       : test_scotch_dgraph_map_cn.c             **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module tests the operation of      **/
/**                the parallel part reconnection mapping  **/
/**                method (strategy letter "n").           **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 28 dec 2026     **/
/**                                 to   : 28 dec 2026     **/
/**                                                        **/
/**   NOTES      : # The input mappings are computed with  **/
/**                  a strategy which yields disconnected  **/
/**                  parts. The pseudo-random generator    **/
/**                  is reset before each mapping, so      **/
/**                  that the mapping computed with the    **/
/**                  "n" method is derived from the same   **/
/**                  initial mapping.                      **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#include <mpi.h>

#include "../libscotch/module.h"
#include "../libscotch/common.h"

#include "ptscotch.h"

#define TEST_STRATDISC              "r{sep=q{strat=h{pass=1}},seq=r{sep=h{pass=1}}x{bal=0}}" /* Strategy yielding disconnected parts */
#define TEST_CASENBR                3             /* Number of test cases */

/* This routine compares two part numbers,
** for sorting them in ascending order.
** It returns:
** - <0, 0 or >0  : as expected by qsort().
*/

static
int
testPartCompare (
const void * const          part0ptr,
const void * const          part1ptr)
{
  const SCOTCH_Num    part0val = *((const SCOTCH_Num *) part0ptr);
  const SCOTCH_Num    part1val = *((const SCOTCH_Num *) part1ptr);

  return ((part0val > part1val) - (part0val < part1val));
}

/*********************/
/*                   */
/* The main routine. */
/*                   */
/*********************/

int
main (
int                 argc,
char *              argv[])
{
  MPI_Comm            proccomm;
  int                 procglbnbr;                 /* Number of processes sharing graph data */
  int                 proclocnum;                 /* Number of this process                 */
  SCOTCH_Dgraph       grafdat;
  SCOTCH_Num          vertglbnbr;
  SCOTCH_Num          vertlocnbr;
  SCOTCH_Num          vertlocnum;
  SCOTCH_Num *        veloloctab;
  SCOTCH_Num *        parotab;                    /* Old mapping, with disconnected parts   */
  SCOTCH_Num *        parttab;                    /* Reconnected mapping                    */
  SCOTCH_Num *        compoldtab;                 /* Components of old mapping              */
  SCOTCH_Num *        compnewtab;                 /* Components of new mapping              */
  SCOTCH_Num          compnbr;
  FILE *              fileptr;
  int                 casenum;
  int                 o;
#ifdef SCOTCH_PTHREAD
  int                 thrdreqlvl;
  int                 thrdprolvl;
#endif /* SCOTCH_PTHREAD */

  static const SCOTCH_Num       archwghttab[7] = { 1, 2, 3, 1, 1, 5, 1 };

  SCOTCH_errorProg (argv[0]);

#ifdef SCOTCH_PTHREAD
  thrdreqlvl = MPI_THREAD_MULTIPLE;
  if (MPI_Init_thread (&argc, &argv, thrdreqlvl, &thrdprolvl) != MPI_SUCCESS) {
    SCOTCH_errorPrint ("main: Cannot initialize (1)");
    exit (EXIT_FAILURE);
  }
#else /* SCOTCH_PTHREAD */
  if (MPI_Init (&argc, &argv) != MPI_SUCCESS) {
    SCOTCH_errorPrint ("main: Cannot initialize (2)");
    exit (EXIT_FAILURE);
  }
#endif /* SCOTCH_PTHREAD */

  if (argc != 2) {
    SCOTCH_errorPrint ("usage: %s graph_file", argv[0]);
    exit (EXIT_FAILURE);
  }

  proccomm = MPI_COMM_WORLD;
  MPI_Comm_size (proccomm, &procglbnbr);          /* Get communicator data */
  MPI_Comm_rank (proccomm, &proclocnum);

  SCOTCH_randomProc (proclocnum);                 /* Record process number to initialize pseudo-random seed */

#ifdef SCOTCH_CHECK_NOAUTO
  fprintf (stderr, "Proc %2d of %2d, pid %d\n", proclocnum, procglbnbr, getpid ());

  if (proclocnum == 0) {                          /* Synchronize on keybord input */
    char           c;

    printf ("Waiting for key press...\n");
    scanf ("%c", &c);
  }
#endif /* SCOTCH_CHECK_NOAUTO */

  if (SCOTCH_dgraphInit (&grafdat, proccomm) != 0) { /* Initialize source graph */
    SCOTCH_errorPrint ("main: cannot initialize graph");
    exit (EXIT_FAILURE);
  }

  fileptr = NULL;
  if ((proclocnum == 0) &&
      ((fileptr = fopen (argv[1], "r")) == NULL)) {
    SCOTCH_errorPrint ("main: cannot open graph file");
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_dgraphLoad (&grafdat, fileptr, -1, 0) != 0) {
    SCOTCH_errorPrint ("main: cannot load graph");
    exit (EXIT_FAILURE);
  }

  if (fileptr != NULL)
    fclose (fileptr);

  SCOTCH_dgraphData (&grafdat, NULL, &vertglbnbr, &vertlocnbr, NULL, NULL, NULL, NULL, &veloloctab, NULL,
                     NULL, NULL, NULL, NULL, NULL, NULL, NULL);

  if (((parotab    = malloc ((vertlocnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
      ((parttab    = malloc ((vertlocnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
      ((compoldtab = malloc ((vertlocnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
      ((compnewtab = malloc ((vertlocnbr + 1) * sizeof (SCOTCH_Num))) == NULL)) {
    SCOTCH_errorPrint ("main: out of memory (1)");
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_dgraphConnected (&grafdat, NULL, &compnbr, compoldtab) != 0) {
    SCOTCH_errorPrint ("main: cannot compute graph components");
    exit (EXIT_FAILURE);
  }
  if (proclocnum == 0)
    printf ("Graph has " SCOTCH_NUMSTRING " connected component(s)\n", compnbr);

  o = 0;
  for (casenum = 0; casenum < TEST_CASENBR; casenum ++) { /* For all test cases */
    SCOTCH_Arch         archdat;
    SCOTCH_Strat        stradat;
    SCOTCH_Num          partnbr;                  /* Number of parts                                   */
    SCOTCH_Num          compoldnbr;
    SCOTCH_Num          compnewnbr;
    SCOTCH_Num          partusenbr;               /* Number of parts in use                            */
    SCOTCH_Num          vertmovnbr;
    SCOTCH_Num          compnum;
    SCOTCH_Num *        compglbtab;               /* Loads of old components, then flags of used parts */
    SCOTCH_Num *        partglbtab;               /* Heaviest old component of every part              */
    SCOTCH_Num          reduloctab[2];
    SCOTCH_Num          reduglbtab[2];
    int                 passnum;

    static const SCOTCH_Num partnbrtab[TEST_CASENBR] = { 5, 7, 13 };

    partnbr = partnbrtab[casenum];
    SCOTCH_archInit (&archdat);
    if (((casenum == 1) ? SCOTCH_archCmpltw (&archdat, partnbr, archwghttab) : SCOTCH_archCmplt (&archdat, partnbr)) != 0) {
      SCOTCH_errorPrint ("main: cannot build architecture");
      exit (EXIT_FAILURE);
    }

    for (passnum = 0; passnum < 2; passnum ++) {  /* Disconnected mapping, then reconnected mapping */
      SCOTCH_stratInit (&stradat);

      if (SCOTCH_stratDgraphMap (&stradat, (passnum == 0) ? TEST_STRATDISC : TEST_STRATDISC "n") != 0) {
        SCOTCH_errorPrint ("main: cannot build strategy");
        exit (EXIT_FAILURE);
      }

      SCOTCH_randomReset ();                      /* Both mappings start from the same state */

      if (SCOTCH_dgraphMap (&grafdat, &archdat, &stradat, (passnum == 0) ? parotab : parttab) != 0) {
        SCOTCH_errorPrint ("main: cannot compute mapping (case %d, pass %d)", casenum, passnum);
        exit (EXIT_FAILURE);
      }
      SCOTCH_stratExit (&stradat);
    }

    if ((SCOTCH_dgraphConnected (&grafdat, parotab, &compoldnbr, compoldtab) != 0) ||
        (SCOTCH_dgraphConnected (&grafdat, parttab, &compnewnbr, compnewtab) != 0)) {
      SCOTCH_errorPrint ("main: cannot compute part components");
      exit (EXIT_FAILURE);
    }

    if (((compglbtab = malloc ((MAX (compoldnbr, partnbr) + 1) * sizeof (SCOTCH_Num))) == NULL) ||
        ((partglbtab = malloc ((partnbr + 1)    * sizeof (SCOTCH_Num))) == NULL)) {
      SCOTCH_errorPrint ("main: out of memory (2)");
      exit (EXIT_FAILURE);
    }

    memset (compglbtab, 0, compoldnbr * sizeof (SCOTCH_Num)); /* Compute loads of old components */
    for (vertlocnum = 0; vertlocnum < vertlocnbr; vertlocnum ++)
      compglbtab[compoldtab[vertlocnum]] += (veloloctab != NULL) ? veloloctab[vertlocnum] : 1;
    MPI_Allreduce (MPI_IN_PLACE, compglbtab, compoldnbr, SCOTCH_NUM_MPI, MPI_SUM, proccomm);

    for (compnum = 0; compnum < partnbr; compnum ++) /* Find heaviest old component of every part */
      partglbtab[compnum] = -1;
    for (vertlocnum = 0; vertlocnum < vertlocnbr; vertlocnum ++) { /* Candidates are local components */
      SCOTCH_Num          partnum;
      SCOTCH_Num          compbst;

      partnum = parotab[vertlocnum];
      compnum = compoldtab[vertlocnum];
      compbst = partglbtab[partnum];
      if ((compbst < 0) ||
          (compglbtab[compnum] > compglbtab[compbst]) ||
          ((compglbtab[compnum] == compglbtab[compbst]) && (compnum < compbst)))
        partglbtab[partnum] = compnum;
    }
    for (compnum = 0; compnum < partnbr; compnum ++) { /* Reduce candidates across processes */
      SCOTCH_Num          compbst;
      SCOTCH_Num          loadbst;

      compbst = partglbtab[compnum];
      loadbst = (compbst >= 0) ? compglbtab[compbst] : -1;
      reduloctab[0] = loadbst;                    /* Heaviest load first, then smallest component */
      MPI_Allreduce (MPI_IN_PLACE, &loadbst, 1, SCOTCH_NUM_MPI, MPI_MAX, proccomm);
      compbst = ((compbst >= 0) && (reduloctab[0] == loadbst)) ? compbst : compoldnbr;
      MPI_Allreduce (MPI_IN_PLACE, &compbst, 1, SCOTCH_NUM_MPI, MPI_MIN, proccomm);
      partglbtab[compnum] = (compbst < compoldnbr) ? compbst : -1;
    }

    for (vertlocnum = 0, vertmovnbr = 0, reduloctab[1] = 0; vertlocnum < vertlocnbr; vertlocnum ++) {
      if (parttab[vertlocnum] != parotab[vertlocnum]) {
        vertmovnbr ++;
        if (partglbtab[parotab[vertlocnum]] == compoldtab[vertlocnum]) /* Vertices of kept components must not move */
          reduloctab[1] = 1;
      }
    }
    reduloctab[0] = vertmovnbr;
    MPI_Allreduce (reduloctab, reduglbtab, 2, SCOTCH_NUM_MPI, MPI_SUM, proccomm);
    if (reduglbtab[1] != 0) {
      if (proclocnum == 0)
        SCOTCH_errorPrint ("main: vertex of kept component moved (case %d)", casenum);
      o = 1;
    }

    memset (compglbtab, 0, partnbr * sizeof (SCOTCH_Num)); /* Count parts in use */
    for (vertlocnum = 0; vertlocnum < vertlocnbr; vertlocnum ++)
      compglbtab[parttab[vertlocnum]] = 1;
    MPI_Allreduce (MPI_IN_PLACE, compglbtab, partnbr, SCOTCH_NUM_MPI, MPI_MAX, proccomm);
    for (compnum = 0, partusenbr = 0; compnum < partnbr; compnum ++)
      partusenbr += compglbtab[compnum];

    if (proclocnum == 0)
      printf ("Case %d: " SCOTCH_NUMSTRING " part component(s) reconnected into " SCOTCH_NUMSTRING " for " SCOTCH_NUMSTRING " part(s), " SCOTCH_NUMSTRING " vertices moved\n",
              casenum, compoldnbr, compnewnbr, partusenbr, reduglbtab[0]);
    if ((compoldnbr <= partnbr) &&                /* Disconnected parts depend on folding, hence on number of processes */
        (proclocnum == 0))
      printf ("Case %d: input mapping is already connected\n", casenum);
    if ((compnbr == 1) && (compnewnbr != partusenbr)) { /* Connected graph: all parts must be connected */
      if (proclocnum == 0)
        SCOTCH_errorPrint ("main: parts not reconnected (case %d)", casenum);
      o = 1;
    }

    free (partglbtab);
    free (compglbtab);
    SCOTCH_archExit (&archdat);
  }

  for (casenum = 0; casenum < 2; casenum ++) {    /* Check the SCOTCH_STRATCONNECTED flag of strategy builders */
    SCOTCH_Strat        stradat;
    SCOTCH_Arch         archdat;
    SCOTCH_Num          compnewnbr;
    SCOTCH_Num          partusenbr;
    SCOTCH_Num *        partglbtab;               /* Gathered mapping, on process 0         */
    int *               partcnttab;               /* Counts and displacements for gathering */
    int *               partdsptab;
    int                 procnum;
    int                 chekval;

    SCOTCH_stratInit (&stradat);

    if (((casenum == 0)
         ? SCOTCH_stratDgraphMapBuild     (&stradat, SCOTCH_STRATCONNECTED, procglbnbr, 7, 0.05)
         : SCOTCH_stratDgraphClusterBuild (&stradat, SCOTCH_STRATCONNECTED, procglbnbr, 100, 0.5, 0.05)) != 0) {
      SCOTCH_errorPrint ("main: cannot build connected strategy (%d)", casenum);
      exit (EXIT_FAILURE);
    }

    SCOTCH_archInit (&archdat);                   /* Partition, or cluster on variable-sized architecture */
    if (((casenum == 0) ? SCOTCH_archCmplt (&archdat, 7) : SCOTCH_archVcmplt (&archdat)) != 0) {
      SCOTCH_errorPrint ("main: cannot build architecture (%d)", casenum);
      exit (EXIT_FAILURE);
    }
    if (SCOTCH_dgraphMap (&grafdat, &archdat, &stradat, parttab) != 0) {
      SCOTCH_errorPrint ("main: cannot compute connected mapping (%d)", casenum);
      exit (EXIT_FAILURE);
    }
    if (SCOTCH_dgraphConnected (&grafdat, parttab, &compnewnbr, compnewtab) != 0) {
      SCOTCH_errorPrint ("main: cannot compute part components");
      exit (EXIT_FAILURE);
    }

    partglbtab = NULL;                            /* Count parts in use on process 0, since part numbers may be sparse */
    if (((partcnttab = malloc (procglbnbr * 2 * sizeof (int))) == NULL) ||
        ((proclocnum == 0) && ((partglbtab = malloc ((vertglbnbr + 1) * sizeof (SCOTCH_Num))) == NULL))) {
      SCOTCH_errorPrint ("main: out of memory (3)");
      exit (EXIT_FAILURE);
    }
    partdsptab = partcnttab + procglbnbr;

    procnum = (int) vertlocnbr;
    MPI_Gather (&procnum, 1, MPI_INT, partcnttab, 1, MPI_INT, 0, proccomm);
    for (procnum = 0, partdsptab[0] = 0; procnum < (procglbnbr - 1); procnum ++)
      partdsptab[procnum + 1] = partdsptab[procnum] + partcnttab[procnum];
    MPI_Gatherv (parttab, (int) vertlocnbr, SCOTCH_NUM_MPI, partglbtab, partcnttab, partdsptab, SCOTCH_NUM_MPI, 0, proccomm);

    chekval = 0;
    if (proclocnum == 0) {
      SCOTCH_Num          vertnum;

      qsort (partglbtab, vertglbnbr, sizeof (SCOTCH_Num), testPartCompare);
      for (vertnum = 0, partusenbr = 0; vertnum < vertglbnbr; vertnum ++) {
        if ((vertnum == 0) || (partglbtab[vertnum] != partglbtab[vertnum - 1]))
          partusenbr ++;
      }
      printf ("Connected strategy (%d): " SCOTCH_NUMSTRING " part component(s) for " SCOTCH_NUMSTRING " part(s)\n",
              casenum, compnewnbr, partusenbr);
      if ((compnbr == 1) && (compnewnbr != partusenbr)) { /* Connected graph: one component per part */
        SCOTCH_errorPrint ("main: parts of connected strategy are not connected (%d)", casenum);
        chekval = 1;
      }
      free (partglbtab);
    }
    MPI_Bcast (&chekval, 1, MPI_INT, 0, proccomm);
    o |= chekval;

    free (partcnttab);
    SCOTCH_archExit  (&archdat);
    SCOTCH_stratExit (&stradat);
  }

  free (compnewtab);
  free (compoldtab);
  free (parttab);
  free (parotab);
  SCOTCH_dgraphExit (&grafdat);

  MPI_Finalize ();

  exit ((o == 0) ? EXIT_SUCCESS : EXIT_FAILURE);
}
