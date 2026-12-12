/* Copyright 2014,2015,2018,2021,2023-2026 IPB, Universite de Bordeaux, INRIA & CNRS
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
/**   NAME       : test_scotch_dgraph_coarsen.c            **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                Clement BARTHELEMY                      **/
/**                                                        **/
/**   FUNCTION   : This module tests the operation of      **/
/**                the SCOTCH_dgraphCoarsen() routine.     **/
/**                                                        **/
/**   DATES      : # Version 6.0  : from : 28 sep 2014     **/
/**                                 to   : 22 may 2018     **/
/**                # Version 6.1  : from : 16 jun 2021     **/
/**                                 to   : 28 dec 2021     **/
/**                # Version 7.0  : from : 03 jul 2023     **/
/**                                 to   : 11 oct 2026     **/
/**                # Version 7.1  : from : 10 dec 2026     **/
/**                                 to   : 10 dec 2026     **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#include <mpi.h>

#include "../libscotch/module.h"
#include "../libscotch/common.h"

#include "ptscotch.h"

static File                 C_fileTab[1] = {      /* File array */
                              { FILEMODER } };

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
  SCOTCH_Num *        partloctab;
  SCOTCH_Dgraph *     finegrafptr;
  SCOTCH_Dgraph       finegraftab[2];
  SCOTCH_Num          finevertglbnbr;
  SCOTCH_Num          finevertlocnbr;
  SCOTCH_Num          finevertlocnum;
  SCOTCH_Dgraph       coargrafdat;
  SCOTCH_Num          coarvertglbnbr;
  SCOTCH_Num          coarvertlocnbr;
  double              coarrat;
#ifdef SCOTCH_PTHREAD
  int                 thrdreqlvl;
  int                 thrdprolvl;
#endif /* SCOTCH_PTHREAD */
  char *              imbastr;
  int                 i;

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

  if (MPI_Barrier (proccomm) != MPI_SUCCESS) {    /* Synchronize for debug */
    SCOTCH_errorPrint ("main: cannot communicate (1)");
    exit (EXIT_FAILURE);
  }

  fileBlockInit (C_fileTab, 1);                   /* Set default stream pointers */
  fileBlockName (C_fileTab, 0) = argv[1];         /* Use provided file           */

  if (SCOTCH_dgraphInit (&finegraftab[0], proccomm) != 0) { /* Initialize fine graph */
    SCOTCH_errorPrint ("main: cannot initialize graph (1)");
    exit (EXIT_FAILURE);
  }

  fileBlockOpenDist (C_fileTab, 1, procglbnbr, proclocnum, 0); /* Open all files */

  if (SCOTCH_dgraphLoad (&finegraftab[0], fileBlockFile (C_fileTab, 0), -1, 0) != 0) {
    SCOTCH_errorPrint ("main: cannot load graph");
    exit (EXIT_FAILURE);
  }

  fileBlockClose (C_fileTab, 1);                  /* Always close explicitely to end eventual (de)compression tasks */

  if (MPI_Barrier (proccomm) != MPI_SUCCESS) {    /* Synchronize for debug */
    SCOTCH_errorPrint ("main: cannot communicate (2)");
    exit (EXIT_FAILURE);
  }

  SCOTCH_dgraphData (&finegraftab[0], NULL, &finevertglbnbr, &finevertlocnbr, NULL, NULL, NULL, NULL, NULL,
                     NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);

  if ((partloctab = malloc (finevertlocnbr * sizeof (SCOTCH_Num))) == NULL) {
    SCOTCH_errorPrint ("main: cannot allocate part array");
    exit (EXIT_FAILURE);
  }

  for (finevertlocnum = 0; finevertlocnum < finevertlocnbr; finevertlocnum ++) { /* Create imbalanced distribution */
    SCOTCH_Num          partnum;

    partnum = finevertlocnum % (3 * procglbnbr);
    partloctab[finevertlocnum] = (partnum >= (procglbnbr - 1)) ? 0 : ((procglbnbr - 1) - partnum);
  }

  coarrat = 0.8;                                  /* Lazy coarsening ratio */

  imbastr     = "";
  finegrafptr = &finegraftab[0];                  /* Point to first graph */
  for (i = 0; i < 6; i ++) {                      /* For all test cases   */
    SCOTCH_Num          coarvertlocmax;
    SCOTCH_Num *        coarvertloctab;
    SCOTCH_Num *        coarvendloctab;
    SCOTCH_Num          coaredgelocnbr;
    SCOTCH_Num          coaredgelocsiz;
    SCOTCH_Num *        multloctab;
    SCOTCH_Num          foldval;
    char *              foldstr;
    char *              coarstr;
    int                 procnum;
    int                 o;

    if (i == 3) {                                 /* Switch to imbalanced fine graph */
      if (SCOTCH_dgraphInit (&finegraftab[1], proccomm) != 0) {
        SCOTCH_errorPrint ("main: cannot initialize graph (2)");
        exit (EXIT_FAILURE);
      }
      if (SCOTCH_dgraphRedist (&finegraftab[0], partloctab, NULL, 0, 0, &finegraftab[1]) != 0) {
        SCOTCH_errorPrint ("main: cannot compute imbalanced redistributed graph");
        exit (EXIT_FAILURE);
      }
      finegrafptr = &finegraftab[1];              /* Point to imbalanced graph */
      imbastr     = ", imbalanced";

      SCOTCH_dgraphData (finegrafptr, NULL, &finevertglbnbr, &finevertlocnbr, NULL, NULL, NULL, NULL, NULL,
                         NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
    }

    switch (i % 3) {                              /* For all groups of three */
      case 0 :
        foldval = SCOTCH_COARSENNONE;
        foldstr = "Plain coarsening";
        break;
      case 1 :
        foldval = SCOTCH_COARSENFOLD;
        foldstr = "Folding";
        break;
      case 2 :
        foldval = SCOTCH_COARSENFOLDDUP;
        foldstr = "Folding with duplication";
        break;
    }

    if (proclocnum == 0)
      printf ("%s%s\n", foldstr, imbastr);

    coarvertlocmax = SCOTCH_dgraphCoarsenVertLocMax (finegrafptr, foldval); /* Get upper bound on size of multinode array */

    if ((multloctab = malloc (coarvertlocmax * 2 * sizeof (SCOTCH_Num))) == NULL) { /* Allocate prescribed size */
      SCOTCH_errorPrint ("main: cannot allocate multinode array");
      exit (EXIT_FAILURE);
    }

    if (SCOTCH_dgraphInit (&coargrafdat, proccomm) != 0) { /* Initialize coarse graph */
      SCOTCH_errorPrint ("main: cannot initialize graph (3)");
      exit (EXIT_FAILURE);
    }

    o = SCOTCH_dgraphCoarsen (finegrafptr, 0, coarrat, foldval, &coargrafdat, multloctab);

    switch (o) {
      case 0 :
        coarstr = ((foldval == SCOTCH_COARSENFOLD) && (proclocnum > (procglbnbr / 2)))
          ? "folded graph not created here"
          : "coarse graph created";
        break;
      case 1 :
        coarstr = "graph could not be coarsened";
        break;
      default :
        coarstr = "cannot create coarse graph";
        o = 2;                                    /* Set unique error flag */
        break;
    }
    if (o == 2) {
      SCOTCH_errorPrint ("main: %s", coarstr);
      exit (EXIT_FAILURE);
    }

    SCOTCH_dgraphData (&coargrafdat, NULL, &coarvertglbnbr, &coarvertlocnbr, NULL, NULL, &coarvertloctab, &coarvendloctab, NULL,
                       NULL, NULL, &coaredgelocnbr, &coaredgelocsiz, NULL, NULL, NULL, NULL);

    if ((o == 0) &&                               /* If coarsening took place             */
        (coarvertglbnbr > 0) &&                   /* And process participated in folding  */
        (SCOTCH_dgraphCheck (&coargrafdat) != 0)) { /* And folded graph is non consistent */
      SCOTCH_errorPrint ("main: invalid coarse graph");
      exit (EXIT_FAILURE);
    }
    if ((o == 0) &&                               /* If coarsening took place            */
        (coarvertglbnbr > 0) &&                   /* And process participated in folding */
        ((coarvendloctab != (coarvertloctab + 1)) || /* And coarse graph is not compact  */
         (coaredgelocsiz != coaredgelocnbr))) {
      SCOTCH_errorPrint ("main: coarse graph is not compact");
      exit (EXIT_FAILURE);
    }

    for (procnum = 0; procnum < procglbnbr; procnum ++) {
      if (coarvertlocnbr > coarvertlocmax) {
        SCOTCH_errorPrint ("main: invalid local multinode array size");
        exit (EXIT_FAILURE);
      }

      if (procnum == proclocnum)
        printf ("%d: %s (" SCOTCH_NUMSTRING " / " SCOTCH_NUMSTRING " / " SCOTCH_NUMSTRING " / %f)\n",
                procnum,
                coarstr,
                finevertlocnbr,
                coarvertlocmax,
                coarvertlocnbr,
                (double) coarvertglbnbr / (double) finevertglbnbr);

      MPI_Barrier (proccomm);
    }

    SCOTCH_dgraphExit (&coargrafdat);
    free (multloctab);
  }

  free (partloctab);
  SCOTCH_dgraphExit (&finegraftab[1]);
  SCOTCH_dgraphExit (&finegraftab[0]);

  MPI_Finalize ();
  exit (EXIT_SUCCESS);
}
