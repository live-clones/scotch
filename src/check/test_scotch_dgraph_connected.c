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
/**   NAME       : test_scotch_dgraph_connected.c          **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module tests the operation of      **/
/**                the SCOTCH_dgraphConnected() routine.   **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 28 dec 2026     **/
/**                                 to   : 28 dec 2026     **/
/**                                                        **/
/**   NOTES      : # Besides the graph read from file,     **/
/**                  the test builds grid graphs with      **/
/**                  holes, whose vertex numbering is      **/
/**                  scrambled or not, so that edges are   **/
/**                  mostly non-local or mostly local,     **/
/**                  and chains of stars which require     **/
/**                  several hooking rounds, so as to      **/
/**                  trigger the different code paths of   **/
/**                  the adaptive algorithm.               **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#include <mpi.h>

#include "../libscotch/module.h"
#include "../libscotch/common.h"

#include "ptscotch.h"

#define TEST_GRIDWIDTH              320           /* Width of the generated grid            */
#define TEST_GRIDHEIGHT             250           /* Height of the generated grid           */
#define TEST_GRIDSCRAMBLE           7919          /* Multiplier of the scrambled numbering  */
#define TEST_STARNBR                4000          /* Number of stars of the generated chain */
#define TEST_STARLEAFNBR            8             /* Number of leaves per star              */
#define TEST_CASENBR                5             /* Number of part cases                   */

/*************************************/
/*                                   */
/* The reference computation routine */
/*                                   */
/*************************************/

/* This routine computes, by breadth-first
** traversal, the connected components of the
** given graph, restricted to vertices of the
** same part if a part array is provided.
** Components are numbered from 0 in ascending
** order of their smallest vertex index, as
** SCOTCH_dgraphConnected() should do.
** It returns:
** - the number of components.
*/

static
SCOTCH_Num
testConnected (
const SCOTCH_Num            baseval,
const SCOTCH_Num            vertnbr,
const SCOTCH_Num * const    verttab,
const SCOTCH_Num * const    vendtab,
const SCOTCH_Num * const    edgetab,
const SCOTCH_Num * const    parttab,              /* Un-based part array, or NULL */
SCOTCH_Num * const          comptab,              /* Un-based component array     */
SCOTCH_Num * const          queutab)              /* Work array of size vertnbr   */
{
  SCOTCH_Num          compnbr;
  SCOTCH_Num          vertnum;

  for (vertnum = 0; vertnum < vertnbr; vertnum ++)
    comptab[vertnum] = -1;

  for (vertnum = 0, compnbr = 0; vertnum < vertnbr; vertnum ++) {
    SCOTCH_Num          queuhead;
    SCOTCH_Num          queutail;

    if (comptab[vertnum] >= 0)                    /* If vertex already in a component */
      continue;

    comptab[vertnum] = compnbr;
    queutab[0] = vertnum;
    for (queuhead = 0, queutail = 1; queuhead < queutail; queuhead ++) {
      SCOTCH_Num          vertcur;
      SCOTCH_Num          edgenum;

      vertcur = queutab[queuhead];
      for (edgenum = verttab[vertcur] - baseval; edgenum < (vendtab[vertcur] - baseval); edgenum ++) {
        SCOTCH_Num          vertend;

        vertend = edgetab[edgenum] - baseval;
        if ((comptab[vertend] < 0) &&
            ((parttab == NULL) || (parttab[vertend] == parttab[vertcur]))) {
          comptab[vertend]     = compnbr;
          queutab[queutail ++] = vertend;
        }
      }
    }
    compnbr ++;
  }

  return (compnbr);
}

/* This routine returns the part of the vertex
** of given un-based global index, for the given
** part case. Since parts only depend on global
** indices, they are the same for the distributed
** graph and for its centralized counterpart.
** It returns:
** - the part value.
*/

static
SCOTCH_Num
testPart (
const int                   casenum,
const SCOTCH_Num            vertnum)
{
  switch (casenum) {
    case 2 :                                      /* Two parts, as stripes */
      return (((vertnum * 7) / 3) % 2);
    case 3 :                                      /* Seven pseudo-random parts */
      return ((SCOTCH_Num) ((((unsigned long) vertnum) * 2654435761UL) % 7));
    default :                                     /* One part per vertex: all vertices are isolated */
      return (vertnum);
  }
}

/******************************/
/*                            */
/* The graph testing routines */
/*                            */
/******************************/

/* This routine computes the connected components
** of the given distributed graph for all part
** cases, and compares them with those computed
** on the centralized graph, gathered on process 0.
** It returns:
** - 0   : if all results are valid.
** - !0  : on error.
*/

static
int
testGraph (
SCOTCH_Dgraph * const       grafptr,
const char * const          nameptr,
MPI_Comm                    proccomm)
{
  SCOTCH_Graph        cgrfdat;                    /* Centralized graph, on process 0        */
  SCOTCH_Num          baseval;
  SCOTCH_Num          vertglbnbr;
  SCOTCH_Num          vertlocnbr;
  SCOTCH_Num          vertlocadj;                 /* Global index of first local vertex     */
  SCOTCH_Num          vertlocnum;
  SCOTCH_Num *        partloctab;
  SCOTCH_Num *        comploctab;
  SCOTCH_Num *        compglbtab;                 /* Gathered components, on process 0      */
  SCOTCH_Num *        cmprtab;                    /* Reference components                   */
  SCOTCH_Num *        cparttab;                   /* Centralized part array                 */
  SCOTCH_Num *        queutab;
  int *               cnttab;                     /* Counts and displacements for gathering */
  int *               dsptab;
  int                 procglbnbr;
  int                 proclocnum;
  int                 procnum;
  int                 casenum;
  int                 o;

  MPI_Comm_size (proccomm, &procglbnbr);
  MPI_Comm_rank (proccomm, &proclocnum);

  SCOTCH_dgraphData (grafptr, &baseval, &vertglbnbr, &vertlocnbr, NULL, NULL, NULL, NULL, NULL, NULL,
                     NULL, NULL, NULL, NULL, NULL, NULL, NULL);
  vertlocadj = 0;
  MPI_Exscan (&vertlocnbr, &vertlocadj, 1, SCOTCH_NUM_MPI, MPI_SUM, proccomm);
  if (proclocnum == 0)                            /* MPI_Exscan leaves receive buffer undefined on first process */
    vertlocadj = 0;

  if (((partloctab = malloc ((vertlocnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
      ((comploctab = malloc ((vertlocnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
      ((cnttab     = malloc (procglbnbr * 2 * sizeof (int)))         == NULL)) {
    SCOTCH_errorPrint ("testGraph: out of memory (1)");
    exit (EXIT_FAILURE);
  }
  dsptab = cnttab + procglbnbr;

  compglbtab =
  cmprtab    =
  cparttab   =
  queutab    = NULL;
  if (proclocnum == 0) {
    if (SCOTCH_graphInit (&cgrfdat) != 0) {
      SCOTCH_errorPrint ("testGraph: cannot initialize centralized graph");
      exit (EXIT_FAILURE);
    }
    if (((compglbtab = malloc ((vertglbnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
        ((cmprtab    = malloc ((vertglbnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
        ((cparttab   = malloc ((vertglbnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
        ((queutab    = malloc ((vertglbnbr + 1) * sizeof (SCOTCH_Num))) == NULL)) {
      SCOTCH_errorPrint ("testGraph: out of memory (2)");
      exit (EXIT_FAILURE);
    }
  }

  if (SCOTCH_dgraphGather (grafptr, (proclocnum == 0) ? &cgrfdat : NULL) != 0) {
    SCOTCH_errorPrint ("testGraph: cannot gather graph");
    exit (EXIT_FAILURE);
  }

  procnum = (int) vertlocnbr;                     /* Gather local vertex counts */
  MPI_Gather (&procnum, 1, MPI_INT, cnttab, 1, MPI_INT, 0, proccomm);
  for (procnum = 0, dsptab[0] = 0; procnum < (procglbnbr - 1); procnum ++)
    dsptab[procnum + 1] = dsptab[procnum] + cnttab[procnum];

  o = 0;
  for (casenum = 0; casenum < TEST_CASENBR; casenum ++) { /* For all test cases           */
    const SCOTCH_Num *  partptr;                  /* Part array to provide to the library */
    SCOTCH_Num          compglbnbr;
    int                 chekval;

    switch (casenum) {
      case 0 :                                    /* Plain connectivity */
        partptr = NULL;
        break;
      case 1 :                                    /* Plain connectivity, Fortran-like convention */
        partptr = (SCOTCH_Num *) grafptr;
        break;
      default :
        for (vertlocnum = 0; vertlocnum < vertlocnbr; vertlocnum ++)
          partloctab[vertlocnum] = testPart (casenum, vertlocnum + vertlocadj);
        partptr = partloctab;
    }

    memset (comploctab, ~0, vertlocnbr * sizeof (SCOTCH_Num));
    chekval = 0;
    if (SCOTCH_dgraphConnected (grafptr, partptr, &compglbnbr, comploctab) != 0) {
      SCOTCH_errorPrint ("testGraph: cannot compute connected components (%s, case %d)", nameptr, casenum);
      chekval = 1;
    }
    MPI_Gatherv (comploctab, (int) vertlocnbr, SCOTCH_NUM_MPI, compglbtab, cnttab, dsptab, SCOTCH_NUM_MPI, 0, proccomm);

    if (proclocnum == 0) {
      SCOTCH_Num          cbasval;
      SCOTCH_Num          cvertnbr;
      SCOTCH_Num *        cverttab;
      SCOTCH_Num *        cvendtab;
      SCOTCH_Num *        cedgetab;
      SCOTCH_Num          cmprnbr;
      SCOTCH_Num          vertnum;

      SCOTCH_graphData (&cgrfdat, &cbasval, &cvertnbr, &cverttab, &cvendtab, NULL, NULL, NULL, &cedgetab, NULL);
      for (vertnum = 0; vertnum < cvertnbr; vertnum ++)
        cparttab[vertnum] = testPart (casenum, vertnum);
      cmprnbr = testConnected (cbasval, cvertnbr, cverttab, cvendtab, cedgetab,
                               (casenum < 2) ? NULL : cparttab, cmprtab, queutab);
      printf ("%s, case %d: " SCOTCH_NUMSTRING " component(s)\n", nameptr, casenum, cmprnbr);

      if ((chekval == 0) &&
          ((compglbnbr != cmprnbr) ||
           (memcmp (compglbtab, cmprtab, cvertnbr * sizeof (SCOTCH_Num)) != 0))) {
        SCOTCH_errorPrint ("testGraph: invalid connected components (%s, case %d)", nameptr, casenum);
        chekval = 1;
      }
    }
    MPI_Allreduce (MPI_IN_PLACE, &chekval, 1, MPI_INT, MPI_MAX, proccomm);
    o |= chekval;
  }

  if (proclocnum == 0) {
    free (queutab);
    free (cparttab);
    free (cmprtab);
    free (compglbtab);
    SCOTCH_graphExit (&cgrfdat);
  }
  free (cnttab);
  free (comploctab);
  free (partloctab);

  return (o);
}

/* This routine builds a distributed grid graph
** with holes and a vertical cut, whose vertex
** numbering is scrambled by the given multiplier.
** Holes are isolated vertices, and the cut splits
** the grid into two halves.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

static
int
testGrid (
SCOTCH_Dgraph * const       grafptr,
const SCOTCH_Num            multval,              /* Multiplier, prime with number of vertices */
const int                   procglbnbr,
const int                   proclocnum)
{
  SCOTCH_Num *        vertloctab;
  SCOTCH_Num *        edgeloctab;
  SCOTCH_Num          edgelocnbr;
  SCOTCH_Num          vertlocnbr;
  SCOTCH_Num          vertlocadj;
  SCOTCH_Num          vertlocnum;
  long long           multinv;                    /* Inverse of multiplier modulo number of vertices   */
  long long           remaval;                    /* Remainders and coefficients of Euclid's algorithm */
  long long           remanxt;
  long long           coefval;
  long long           coefnxt;

  const SCOTCH_Num    vertglbnbr = TEST_GRIDWIDTH * TEST_GRIDHEIGHT;

  for (remaval = vertglbnbr, remanxt = multval, coefval = 0, coefnxt = 1; remanxt != 0; ) { /* Extended Euclid's algorithm */
    long long           quotval;
    long long           tempval;

    quotval = remaval / remanxt;
    tempval = remaval - quotval * remanxt;
    remaval = remanxt;
    remanxt = tempval;
    tempval = coefval - quotval * coefnxt;
    coefval = coefnxt;
    coefnxt = tempval;
  }
  multinv = (coefval < 0) ? (coefval + vertglbnbr) : coefval;

  vertlocnbr = vertglbnbr / procglbnbr + ((proclocnum < (vertglbnbr % procglbnbr)) ? 1 : 0);
  vertlocadj = proclocnum * (vertglbnbr / procglbnbr) +
               ((proclocnum < (vertglbnbr % procglbnbr)) ? proclocnum : (vertglbnbr % procglbnbr));

  if (((vertloctab = malloc ((vertlocnbr + 1) * sizeof (SCOTCH_Num)))     == NULL) ||
      ((edgeloctab = malloc ((vertlocnbr * 4 + 1) * sizeof (SCOTCH_Num))) == NULL)) {
    SCOTCH_errorPrint ("testGrid: out of memory");
    return (1);
  }

  for (vertlocnum = 0, edgelocnbr = 0; vertlocnum < vertlocnbr; vertlocnum ++) {
    SCOTCH_Num          cellnum;
    SCOTCH_Num          cellx;
    SCOTCH_Num          celly;
    int                 dirnum;

    vertloctab[vertlocnum] = edgelocnbr;
    cellnum = (SCOTCH_Num) ((((long long) (vertlocnum + vertlocadj)) * multval) % vertglbnbr);
    cellx   = cellnum % TEST_GRIDWIDTH;
    celly   = cellnum / TEST_GRIDWIDTH;
    if (((cellx * 13 + celly * 7) % 29) == 0)     /* If cell is a hole, it has no neighbors */
      continue;

    for (dirnum = 0; dirnum < 4; dirnum ++) {
      static const int    dirxtab[4] = { -1, 1,  0, 0 };
      static const int    dirytab[4] = {  0, 0, -1, 1 };
      SCOTCH_Num          cendx;
      SCOTCH_Num          cendy;

      cendx = cellx + dirxtab[dirnum];
      cendy = celly + dirytab[dirnum];
      if ((cendx < 0) || (cendx >= TEST_GRIDWIDTH) || (cendy < 0) || (cendy >= TEST_GRIDHEIGHT) ||
          (((cendx * 13 + cendy * 7) % 29) == 0) || /* If neighbor is a hole */
          ((cellx < (TEST_GRIDWIDTH / 2)) != (cendx < (TEST_GRIDWIDTH / 2)))) /* Or across the cut */
        continue;

      edgeloctab[edgelocnbr ++] = (SCOTCH_Num) ((((long long) (cendy * TEST_GRIDWIDTH + cendx)) * multinv) % vertglbnbr);
    }
  }
  vertloctab[vertlocnbr] = edgelocnbr;

  if (SCOTCH_dgraphBuild (grafptr, 0, vertlocnbr, vertlocnbr, vertloctab, NULL, NULL, NULL,
                          edgelocnbr, vertlocnbr * 4, edgeloctab, NULL, NULL) != 0) {
    SCOTCH_errorPrint ("testGrid: cannot build graph");
    return (1);
  }

  return (0);                                     /* Arrays are freed with graph by caller */
}

/* This routine builds distributed chains of
** stars, split into (procglbnbr - 1) groups.
** The centers of the stars of every group are
** linked in a chain. Process p holds the centers
** of the stars of group (p - 1), then the leaves
** of the stars of group p, so that leaves are
** numbered before their centers, and are held by
** another process. Leaves are numbered in reverse
** order of their stars, so that the smallest
** labels are at the end of the chain. Since local
** contraction is not effective, and most leaves
** remain roots after the first hooking round,
** more rounds are needed, in which centers hook
** remote roots.
** It returns:
** - 0   : on success.
** - 1   : if the graph cannot be built.
** - 2   : if there are not enough processes.
*/

static
SCOTCH_Num
testStarsBase (                                   /* Global number of first star of group */
const SCOTCH_Num            grupnum,
const int                   grupnbr)
{
  return ((SCOTCH_Num) ((((long long) grupnum) * TEST_STARNBR) / grupnbr));
}

static
SCOTCH_Num
testStarsVert (                                   /* Global number of first vertex of process */
const int                   procnum,
const int                   grupnbr)
{
  SCOTCH_Num          starnbr;

  starnbr = (procnum > grupnbr) ? TEST_STARNBR : testStarsBase (procnum, grupnbr); /* Stars whose leaves are on previous processes */
  return (starnbr * TEST_STARLEAFNBR +            /* Leaves of these stars                                                         */
          ((procnum > 0) ? testStarsBase (procnum - 1, grupnbr) : 0)); /* Centers on previous processes                            */
}

static
int
testStars (
SCOTCH_Dgraph * const       grafptr,
const int                   procglbnbr,
const int                   proclocnum)
{
  SCOTCH_Num *        vertloctab;
  SCOTCH_Num *        edgeloctab;
  SCOTCH_Num          edgelocnbr;
  SCOTCH_Num          edgelocsiz;
  SCOTCH_Num          vertlocnbr;
  SCOTCH_Num          vertlocnum;
  SCOTCH_Num          starnum;
  SCOTCH_Num          starnnd;
  SCOTCH_Num          leafnum;

  const int           grupnbr = procglbnbr - 1;

  if (grupnbr < 1)                                /* Leaves and centers cannot be on different processes */
    return (2);

  vertlocnbr = testStarsVert (proclocnum + 1, grupnbr) - testStarsVert (proclocnum, grupnbr);
  edgelocsiz = vertlocnbr * (TEST_STARLEAFNBR + 2);
  if (((vertloctab = malloc ((vertlocnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
      ((edgeloctab = malloc ((edgelocsiz + 1) * sizeof (SCOTCH_Num))) == NULL)) {
    SCOTCH_errorPrint ("testStars: out of memory");
    return (1);
  }

  vertlocnum = 0;
  edgelocnbr = 0;
  if (proclocnum > 0) {                           /* Centers of stars of group (proclocnum - 1)    */
    const SCOTCH_Num    leafbas = testStarsVert (proclocnum - 1, grupnbr) + /* First leaf of group */
                                  ((proclocnum > 1) ? (testStarsBase (proclocnum - 1, grupnbr) - testStarsBase (proclocnum - 2, grupnbr)) : 0);
    const SCOTCH_Num    centbas = testStarsVert (proclocnum,     grupnbr);
    const SCOTCH_Num    starbas = testStarsBase (proclocnum - 1, grupnbr);

    for (starnum = starbas, starnnd = testStarsBase (proclocnum, grupnbr); starnum < starnnd; starnum ++) {
      vertloctab[vertlocnum ++] = edgelocnbr;
      if (starnum > starbas)                      /* Link center to previous center of group */
        edgeloctab[edgelocnbr ++] = centbas + starnum - starbas - 1;
      for (leafnum = 0; leafnum < TEST_STARLEAFNBR; leafnum ++) /* Leaves of stars are in reverse order */
        edgeloctab[edgelocnbr ++] = leafbas + (starnnd - 1 - starnum) * TEST_STARLEAFNBR + leafnum;
      if (starnum < (starnnd - 1))                /* Link center to next center of group */
        edgeloctab[edgelocnbr ++] = centbas + starnum - starbas + 1;
    }
  }
  if (proclocnum < grupnbr) {                     /* Leaves of stars of group proclocnum, in reverse order */
    const SCOTCH_Num    centbas = testStarsVert (proclocnum + 1, grupnbr);
    const SCOTCH_Num    starbas = testStarsBase (proclocnum,     grupnbr);

    for (starnnd = testStarsBase (proclocnum + 1, grupnbr), starnum = starnnd - 1; starnum >= starbas; starnum --) {
      for (leafnum = 0; leafnum < TEST_STARLEAFNBR; leafnum ++) {
        vertloctab[vertlocnum ++] = edgelocnbr;
        edgeloctab[edgelocnbr ++] = centbas + starnum - starbas;
      }
    }
  }
  vertloctab[vertlocnum] = edgelocnbr;

  if (SCOTCH_dgraphBuild (grafptr, 0, vertlocnbr, vertlocnbr, vertloctab, NULL, NULL, NULL,
                          edgelocnbr, edgelocsiz, edgeloctab, NULL, NULL) != 0) {
    SCOTCH_errorPrint ("testStars: cannot build graph");
    return (1);
  }

  return (0);                                     /* Arrays are freed with graph by caller */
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
  SCOTCH_Num *        vertloctab;
  SCOTCH_Num *        edgeloctab;
  FILE *              file;
  int                 gridnum;
  int                 o;
#ifdef SCOTCH_PTHREAD
  int                 thrdreqlvl;
  int                 thrdprolvl;
#endif /* SCOTCH_PTHREAD */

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
    SCOTCH_errorPrint ("main: cannot initialize graph (1)");
    exit (EXIT_FAILURE);
  }

  file = NULL;
  if ((proclocnum == 0) &&
      ((file = fopen (argv[1], "r")) == NULL)) {
    SCOTCH_errorPrint ("main: cannot open graph file");
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_dgraphLoad (&grafdat, file, -1, 0) != 0) {
    SCOTCH_errorPrint ("main: cannot load graph");
    exit (EXIT_FAILURE);
  }

  if (file != NULL)
    fclose (file);

  o = testGraph (&grafdat, argv[1], proccomm);
  SCOTCH_dgraphExit (&grafdat);

  for (gridnum = 0; gridnum < 3; gridnum ++) {    /* Local grid, scrambled grid, then chains of stars */
    static const char * const gridnametab[3] = { "local grid", "scrambled grid", "chains of stars" };

    if (SCOTCH_dgraphInit (&grafdat, proccomm) != 0) {
      SCOTCH_errorPrint ("main: cannot initialize graph (2)");
      exit (EXIT_FAILURE);
    }
    switch ((gridnum < 2) ? testGrid (&grafdat, (gridnum == 0) ? 1 : TEST_GRIDSCRAMBLE, procglbnbr, proclocnum)
                          : testStars (&grafdat, procglbnbr, proclocnum)) {
      case 0 :
        break;
      case 2 :                                    /* If graph cannot be built with this number of processes */
        SCOTCH_dgraphExit (&grafdat);
        continue;
      default :
        exit (EXIT_FAILURE);
    }
    if (SCOTCH_dgraphCheck (&grafdat) != 0) {
      SCOTCH_errorPrint ("main: invalid generated graph");
      exit (EXIT_FAILURE);
    }

    o |= testGraph (&grafdat, gridnametab[gridnum], proccomm);

    SCOTCH_dgraphData (&grafdat, NULL, NULL, NULL, NULL, NULL, &vertloctab, NULL, NULL, NULL,
                       NULL, NULL, NULL, &edgeloctab, NULL, NULL, NULL);
    SCOTCH_dgraphExit (&grafdat);
    free (edgeloctab);
    free (vertloctab);
  }

  MPI_Finalize ();
  exit ((o == 0) ? EXIT_SUCCESS : EXIT_FAILURE);
}
