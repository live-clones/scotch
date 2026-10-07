/* Copyright 2025,2026 IPB, Universite de Bordeaux, INRIA & CNRS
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
/**   NAME       : test_scotch_dgraph_quotient.c           **/
/**                                                        **/
/**   AUTHOR     : Xavier MULLER                           **/
/**                                                        **/
/**   FUNCTION   : This module tests the operation of      **/
/**                the SCOTCH_dgraphQuotient()             **/
/**                routine.                                **/
/**                                                        **/
/**   DATES      : # Version 7.1  : from : 28 feb 2025     **/
/**                                 to   : 07 oct 2026     **/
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

/*
**  The type and structure definitions.
*/

typedef struct GraphSortEdge_ {
  SCOTCH_Num                vertend;
  SCOTCH_Num                edgenum;
} GraphSortEdge;

/*****************************************/
/*                                       */
/* The edgetax and corresponding         */
/* edlotax sort routine.                 */
/*                                       */
/*****************************************/

static
void
graphSort (
SCOTCH_Graph * const        coargrafptr)
{
  SCOTCH_Num *        coarverttax;
  SCOTCH_Num *        coarvendtax;
  SCOTCH_Num          coarvertnum;
  SCOTCH_Num          coarvertnbr;
  SCOTCH_Num          coarvertnnd;
  SCOTCH_Num *        coaredgetax;
  SCOTCH_Num *        coaredlotax;
  SCOTCH_Num          coardegrmax;
  SCOTCH_Num          baseval;
  SCOTCH_Num          sortnum;
  GraphSortEdge *     sorttab;
  SCOTCH_Num *        edlosorttab;

  SCOTCH_graphData (coargrafptr,  &baseval,
                    &coarvertnbr, &coarverttax, &coarvendtax, NULL, NULL,
                    NULL, &coaredgetax, &coaredlotax);
  coarverttax -= baseval;
  coarvendtax -= baseval;
  coaredgetax -= baseval;
  coaredlotax -= baseval;                         /* There will always be coarse edge loads */

  SCOTCH_graphStat (coargrafptr, NULL, NULL, NULL, NULL, NULL, NULL, &coardegrmax, NULL, NULL, NULL, NULL, NULL, NULL, NULL);

  if (memAllocGroup ((void **) (void *)
                     &sorttab,     (size_t) (coardegrmax * sizeof (GraphSortEdge)),
                     &edlosorttab, (size_t) (coardegrmax * sizeof (SCOTCH_Num)), NULL) == NULL) {
    errorPrint ("graphSort: out of memory");
    return;
  }

  for (coarvertnum = baseval,
       coarvertnnd = baseval + coarvertnbr;
       coarvertnum < coarvertnnd; coarvertnum ++) {
    SCOTCH_Num          coaredgenum;
    SCOTCH_Num          coardegrval;

    coaredgenum = coarverttax[coarvertnum];
    coardegrval = coarvendtax[coarvertnum] - coarverttax[coarvertnum];
    for (sortnum = 0; sortnum < coardegrval; sortnum ++) {
      sorttab[sortnum].vertend = coaredgetax[coaredgenum + sortnum];
      sorttab[sortnum].edgenum = coaredgenum + sortnum;
    }

    intSort2asc1 (sorttab, coardegrval);

    for (sortnum = 0; sortnum < coardegrval; sortnum ++) {
      coaredgetax[coaredgenum + sortnum] = sorttab[sortnum].vertend;
      edlosorttab[sortnum] = coaredlotax[sorttab[sortnum].edgenum];
    }

    memCpy (coaredlotax + coaredgenum, edlosorttab, coardegrval * sizeof (SCOTCH_Num));
  }

  memFree (sorttab);                              /* Free group leader */
}

/*********************/
/*                   */
/* The main routine. */
/*                   */
/*********************/

int
main (
int                         argc,
char *                      argv[])
{
  SCOTCH_Graph        cogrdat;                    /* Context graph binding */
  MPI_Comm            proccomm;
  int                 procglbnbr;                 /* Number of processes sharing graph data */
  int                 proclocnum;                 /* Number of this process                 */
  SCOTCH_Num          finevertglbnbr;
  SCOTCH_Num          finevertlocnbr;
  SCOTCH_Num          finevertlocnum;
  SCOTCH_Num          finevertgstnbr;
  SCOTCH_Num          baseval;
  SCOTCH_Dgraph       dfinegrfdat;
  SCOTCH_Dgraph       dcoargrfdat;
  SCOTCH_Graph        cfinegrfdat;
  SCOTCH_Graph        ccoargrfdat;
  SCOTCH_Num          coarvertglbnbr;
  SCOTCH_Num          coarvertlocnbr;
  SCOTCH_Num          coarvertlocbas;
  SCOTCH_Context      contdat;

  SCOTCH_Num *        finecoarloctab = NULL;
  SCOTCH_Num *        finecoarglbtab = NULL;
  int *               recvcnttab     = NULL;
  int *               recvdsptab     = NULL;
  FILE *              fileptr        = NULL;

  SCOTCH_errorProg (argv[0]);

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

  if (argc != 5)
    SCOTCH_errorPrint ("usage: %s graph_file quotvertnbr output_file1 output_file2", argv[0]);

  coarvertglbnbr = atoi(argv[2]);                 /* Get the number of quotient vertices */
  proccomm = MPI_COMM_WORLD;
  MPI_Comm_size (proccomm, &procglbnbr);          /* Get communicator data */
  MPI_Comm_rank (proccomm, &proclocnum);

#ifdef SCOTCH_CHECK_NOAUTO
  fprintf (stderr, "Proc %2d of %2d, pid %d\n", proclocnum, procglbnbr, getpid ());

  if (proclocnum == 0) {                          /* Synchronize on keybord input */
    char                c;

    printf ("Waiting for key press...\n");
    scanf  ("%c", &c);
  }
#endif /* SCOTCH_CHECK_NOAUTO */

  if (MPI_Barrier (proccomm) != MPI_SUCCESS) {    /* Synchronize for debug */
    SCOTCH_errorPrint ("main: cannot communicate (1)");
    exit (EXIT_FAILURE);
  }

  fileBlockInit (C_fileTab, 1);                   /* Set default stream pointers */
  fileBlockName (C_fileTab, 0) = argv[1];         /* Use provided file           */

  if (SCOTCH_dgraphInit (&dfinegrfdat, proccomm) != 0) { /* Initialize source graph */
    SCOTCH_errorPrint ("main: cannot initialize graph (1)");
    exit (EXIT_FAILURE);
  }

  fileBlockOpenDist (C_fileTab, 1, procglbnbr, proclocnum, 0); /* Open all files */

  if (SCOTCH_dgraphLoad (&dfinegrfdat, fileBlockFile (C_fileTab, 0), -1, 0) != 0) {
    SCOTCH_errorPrint ("main: cannot load graph");
    exit (EXIT_FAILURE);
  }

  fileBlockClose (C_fileTab, 1);                  /* Always close explicitely to end eventual (un)compression tasks */

  if (MPI_Barrier (proccomm) != MPI_SUCCESS) {    /* Synchronize for debug */
    SCOTCH_errorPrint ("main: cannot communicate (2)");
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_dgraphGhst (&dfinegrfdat) != 0) {
    SCOTCH_errorPrint ("main: cannot compute ghost edge array");
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_dgraphInit (&dcoargrfdat, proccomm) != 0) { /* Initialize quotient graph */
    SCOTCH_errorPrint ("main: cannot initialize graph (2)");
    exit (EXIT_FAILURE);
  }

  SCOTCH_dgraphData (&dfinegrfdat, &baseval, &finevertglbnbr, &finevertlocnbr, NULL, &finevertgstnbr, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);

  if ((finecoarloctab = memAlloc (finevertgstnbr * sizeof (SCOTCH_Num))) == NULL) {
    SCOTCH_errorPrint ("main: out of memory (1)");
    exit (EXIT_FAILURE);
  }

  intRandInit (&intranddat);                      /* Initialize random generator */

  coarvertlocnbr = DATASIZE (coarvertglbnbr, procglbnbr, proclocnum);
  coarvertlocbas = DATASCAN (coarvertglbnbr, procglbnbr, proclocnum);
  for (finevertlocnum = 0; finevertlocnum < finevertlocnbr; finevertlocnum ++) {
    if (finevertlocnum < coarvertlocnbr)
      finecoarloctab[finevertlocnum] = (coarvertlocbas + finevertlocnum) + baseval; /* Ensure that we have at least one finevertlocnum per coarvertlocnum */
    else
      finecoarloctab[finevertlocnum] = intRandVal (&intranddat, coarvertglbnbr) + baseval;
  }

  if (SCOTCH_dgraphQuotient (&dfinegrfdat, coarvertglbnbr, finecoarloctab, &dcoargrfdat) != 0) {
    SCOTCH_errorPrint ("main: cannot quotient dgraph (2)");
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_graphInit (&ccoargrfdat) != 0) {
    SCOTCH_errorPrint ("main: cannot initialize graph");
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_dgraphGather (&dcoargrfdat, &ccoargrfdat) != 0) {
    SCOTCH_errorPrint ("main: cannot gather quotient graph");
    exit (EXIT_FAILURE);
  }

  graphSort (&ccoargrfdat);                       /* Sort edgetax and velotax for comparison */

  if (proclocnum == 0) {
    if ((fileptr = fopen (argv[3], "w")) == NULL) {
      SCOTCH_errorPrint ("main: cannot open file");
      exit (EXIT_FAILURE);
    }

    if (SCOTCH_graphSave (&ccoargrfdat, fileptr) != 0) {
      SCOTCH_errorPrint ("main: cannot save graph");
      exit (EXIT_FAILURE);
    }
  }

  if ((proclocnum == 0) && (finecoarglbtab = memAlloc (finevertglbnbr * sizeof (SCOTCH_Num))) == NULL) {
    SCOTCH_errorPrint ("main: out of memory (2)");
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_graphInit (&cfinegrfdat) != 0) {     /* Initialize centralize fine source graph */
    SCOTCH_errorPrint ("main: cannot initialize graph");
    exit (EXIT_FAILURE);
  }

  if (SCOTCH_dgraphGather (&dfinegrfdat, &cfinegrfdat) != 0) {
    SCOTCH_errorPrint ("main: cannot gather fine graph");
    exit (EXIT_FAILURE);
  }

  if (memAllocGroup ((void **) (void *)
                     &recvcnttab, (size_t) (procglbnbr * sizeof (int)),
                     &recvdsptab, (size_t) (procglbnbr * sizeof (int)), NULL) == NULL) {
    SCOTCH_errorPrint ("main: out of memory (3)");
    exit (EXIT_FAILURE);
  }
  memSet (recvcnttab, 0,  procglbnbr * 2 * sizeof (int));

  if (SCOTCH_contextInit (&contdat) != 0) {
    SCOTCH_errorPrint ("main: cannot init context");
    exit (EXIT_FAILURE);
  }

  SCOTCH_contextOptionSetNum (&contdat, SCOTCH_OPTIONNUMDETERMINISTIC, 1);
  SCOTCH_contextBindGraph    (&contdat, &cfinegrfdat, &cogrdat);

  if (proclocnum == 0) {
    SCOTCH_Num          procnum;

    for (procnum = 0; procnum < procglbnbr; procnum++) {
      recvcnttab[procnum] = DATASIZE (finevertglbnbr, procglbnbr, procnum);
      recvdsptab[procnum] = DATASCAN (finevertglbnbr, procglbnbr, procnum);
    }
  }

  if (MPI_Gatherv (finecoarloctab, finevertlocnbr, SCOTCH_NUM_MPI,
                   finecoarglbtab, recvcnttab, recvdsptab, SCOTCH_NUM_MPI, 0, proccomm) != MPI_SUCCESS) {
    SCOTCH_errorPrint ("main: cannot gather");
    exit (EXIT_FAILURE);
  }

  if (proclocnum == 0) {
    SCOTCH_graphFree (&ccoargrfdat);

    if (SCOTCH_graphQuotient (&cogrdat, coarvertglbnbr, finecoarglbtab, &ccoargrfdat) != 0) {
      SCOTCH_errorPrint ("main: cannot compute quotient graph");
      exit (EXIT_FAILURE);
    }
    else {
      if ((fileptr = fopen (argv[4], "w")) == NULL) {
        SCOTCH_errorPrint ("main: cannot open file");
        exit (EXIT_FAILURE);
      }

      if (SCOTCH_graphSave (&ccoargrfdat, fileptr) != 0) {
        SCOTCH_errorPrint ("main: cannot save graph");
        exit (EXIT_FAILURE);
      }
    }
    free (finecoarglbtab);
  }

  free (finecoarloctab);
  free (recvcnttab);

  SCOTCH_dgraphExit (&dfinegrfdat);
  SCOTCH_dgraphExit (&dcoargrfdat);
  SCOTCH_graphExit  (&cfinegrfdat);
  SCOTCH_graphExit  (&ccoargrfdat);

  MPI_Finalize ();

  exit (EXIT_SUCCESS);
}
