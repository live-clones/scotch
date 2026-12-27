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
/**   NAME       : test_scotch_graph_connected.c           **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module tests the operation of      **/
/**                the SCOTCH_graphConnected() routine.    **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 21 dec 2026     **/
/**                                 to   : 21 dec 2026     **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#include <stdio.h>
#if (((defined __STDC_VERSION__) && (__STDC_VERSION__ >= 199901L)) || (defined HAVE_STDINT_H))
#include <stdint.h>
#endif /* (((defined __STDC_VERSION__) && (__STDC_VERSION__ >= 199901L)) || (defined HAVE_STDINT_H)) */
#include <stdlib.h>
#include <string.h>

#include "../libscotch/module.h"
#include "../libscotch/common.h"

#include "scotch.h"

#define TEST_THRDMAX                4             /* Maximum number of threads to test */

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
** SCOTCH_graphConnected() should do.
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
          comptab[vertend] = compnbr;
          queutab[queutail ++] = vertend;
        }
      }
    }
    compnbr ++;
  }

  return (compnbr);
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
  SCOTCH_Graph        grafdat;
  SCOTCH_Num          baseval;
  SCOTCH_Num          vertnbr;
  SCOTCH_Num          vertnum;
  SCOTCH_Num *        verttab;
  SCOTCH_Num *        vendtab;
  SCOTCH_Num *        edgetab;
  SCOTCH_Num *        parttab;
  SCOTCH_Num *        comptab;                    /* Components computed by the library */
  SCOTCH_Num *        cmprtab;                    /* Reference components               */
  SCOTCH_Num *        queutab;
  SCOTCH_Num          compnbr;
  SCOTCH_Num          cmprnbr;
  FILE *              fileptr;
  int                 casenum;
  int                 o;

  SCOTCH_errorProg (argv[0]);

  if (argc != 2) {
    SCOTCH_errorPrint ("usage: %s graph_file", argv[0]);
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_graphInit (&grafdat) != 0) {
    SCOTCH_errorPrint ("main: cannot initialize graph");
    exit (EXIT_FAILURE);
  }

  if ((fileptr = fopen (argv[1], "r")) == NULL) {
    SCOTCH_errorPrint ("main: cannot open file");
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_graphLoad (&grafdat, fileptr, -1, 0) != 0) {
    SCOTCH_errorPrint ("main: cannot load graph");
    exit (EXIT_FAILURE);
  }

  fclose (fileptr);

  SCOTCH_graphData (&grafdat, &baseval, &vertnbr, &verttab, &vendtab, NULL, NULL, NULL, &edgetab, NULL);

  if (((parttab = malloc ((vertnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
      ((comptab = malloc ((vertnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
      ((cmprtab = malloc ((vertnbr + 1) * sizeof (SCOTCH_Num))) == NULL) ||
      ((queutab = malloc ((vertnbr + 1) * sizeof (SCOTCH_Num))) == NULL)) {
    SCOTCH_errorPrint ("main: out of memory");
    exit (EXIT_FAILURE);
  }

  o = 0;
  for (casenum = 0; casenum < 4; casenum ++) {    /* For all test cases                   */
    const SCOTCH_Num *  partptr;                  /* Part array to provide to the library */
    int                 thrdnbr;

    switch (casenum) {
      case 0 :                                    /* Plain connectivity */
        partptr = NULL;
        break;
      case 1 :                                    /* Plain connectivity, Fortran-like convention */
        partptr = (SCOTCH_Num *) &grafdat;
        break;
      case 2 :                                    /* Two parts, as stripes */
        for (vertnum = 0; vertnum < vertnbr; vertnum ++)
          parttab[vertnum] = ((vertnum * 7) / 3) % 2;
        partptr = parttab;
        break;
      default :                                   /* Seven pseudo-random parts */
        for (vertnum = 0; vertnum < vertnbr; vertnum ++)
          parttab[vertnum] = (SCOTCH_Num) ((((unsigned long) vertnum) * 2654435761UL) % 7);
        partptr = parttab;
    }

    cmprnbr = testConnected (baseval, vertnbr, verttab, vendtab, edgetab,
                             (casenum < 2) ? NULL : parttab, cmprtab, queutab);
    printf ("Case %d: " SCOTCH_NUMSTRING " component(s)\n", casenum, cmprnbr);

    for (thrdnbr = 0; thrdnbr <= TEST_THRDMAX; thrdnbr ++) { /* Default context, then 1 to TEST_THRDMAX threads */
      SCOTCH_Context      contdat;
      SCOTCH_Graph        cgrfdat;                /* Context graph */
      SCOTCH_Graph *      grafptr;

      grafptr = &grafdat;
      if (thrdnbr > 0) {
        SCOTCH_contextInit (&contdat);
        if (SCOTCH_contextThreadSpawn (&contdat, thrdnbr, NULL) != 0) { /* If threads not available, skip test */
          SCOTCH_contextExit (&contdat);
          continue;
        }
        SCOTCH_graphInit (&cgrfdat);
        if (SCOTCH_contextBindGraph (&contdat, &grafdat, &cgrfdat) != 0) {
          SCOTCH_errorPrint ("main: cannot bind context");
          exit (EXIT_FAILURE);
        }
        grafptr = &cgrfdat;
        if (casenum == 1)                         /* Reference must be to the graph passed to the routine */
          partptr = (SCOTCH_Num *) &cgrfdat;
      }
      else if (casenum == 1)
        partptr = (SCOTCH_Num *) &grafdat;

      memset (comptab, ~0, vertnbr * sizeof (SCOTCH_Num));
      if (SCOTCH_graphConnected (grafptr, partptr, &compnbr, comptab) != 0) {
        SCOTCH_errorPrint ("main: cannot compute connected components (case %d, %d thread(s))", casenum, thrdnbr);
        o = 1;
      }
      else if ((compnbr != cmprnbr) ||
               (memcmp (comptab, cmprtab, vertnbr * sizeof (SCOTCH_Num)) != 0)) {
        SCOTCH_errorPrint ("main: invalid connected components (case %d, %d thread(s))", casenum, thrdnbr);
        o = 1;
      }

      if (thrdnbr > 0) {
        SCOTCH_graphExit   (&cgrfdat);
        SCOTCH_contextExit (&contdat);
      }
    }
  }

  free (queutab);
  free (cmprtab);
  free (comptab);
  free (parttab);
  SCOTCH_graphExit (&grafdat);

  exit ((o == 0) ? EXIT_SUCCESS : EXIT_FAILURE);
}
