/* Copyright 2010,2023,2024,2026 IPB, Universite de Bordeaux, INRIA & CNRS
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
/**   NAME       : comm.c                                  **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module contains the large size     **/
/**                communication handling routines.        **/
/**                                                        **/
/**    DATES     : # Version 5.1  : from : 30 jul 2010     **/
/**                                 to   : 30 jul 2010     **/
/**                # Version 7.0  : from : 19 jan 2023     **/
/**                                 to   : 26 dec 2026     **/
/**                                                        **/
/************************************************************/

/*
** The defines and includes.
*/

#define SCOTCH_COMM

#include "module.h"
#include "common.h"
#include "comm.h"

/************************************/
/*                                  */
/* These routines handle large size */
/* communications                   */
/*                                  */
/************************************/

/* This routine converts count and displacement
** arrays into int arrays for MPI. Displacements
** are made relative to their minimum value, so
** that only the extent of the data must fit in
** an int, and not the possibly based indices
** themselves (e.g. procdsptab, which holds based
** values). The data pointer is moved accordingly.
** It returns:
** - 0   : if all values fit in an int.
** - !0  : on error.
*/

static
int
commConvert (
const Gnum * const          datacnttab,
const Gnum * const          datadsptab,
const int                   procglbnbr,
int * const                 idatcnttab,
int * const                 idatdsptab,
MPI_Datatype                typeval,
void ** const               datptr)
{
  MPI_Aint            typelbval;
  MPI_Aint            typeextval;
  Gnum                idatdspmin;
  int                 procnum;

  for (procnum = 1, idatdspmin = datadsptab[0]; procnum < procglbnbr; procnum ++) {
    if (datadsptab[procnum] < idatdspmin)
      idatdspmin = datadsptab[procnum];
  }

  for (procnum = 0; procnum < procglbnbr; procnum ++) {
    idatcnttab[procnum] = (int) datacnttab[procnum];
    idatdsptab[procnum] = (int) (datadsptab[procnum] - idatdspmin);
    if (((Gnum) idatcnttab[procnum] != datacnttab[procnum]) ||
        ((Gnum) idatdsptab[procnum] != (datadsptab[procnum] - idatdspmin)))
      return (1);
  }

  MPI_Type_get_extent (typeval, &typelbval, &typeextval);
  *datptr = (void *) ((byte *) *datptr + idatdspmin * (Gnum) typeextval);

  return (0);
}

/*
**
*/

int
commAllgatherv (
void * const                senddattab,
const Gnum                  sendcntnbr,
MPI_Datatype                sendtypval,
void * const                recvdattab,
const Gnum * const          recvcnttab,
const Gnum * const          recvdsptab,
MPI_Datatype                recvtypval,
MPI_Comm                    comm)
{
  void *              recvdatptr;
  int * restrict      ircvcnttab;
  int * restrict      ircvdsptab;
  int                 procglbnbr;
  int                 o;

  if (sizeof (Gnum) == sizeof (int))              /* If no integer size issue, directly call the MPI routine */
    return (MPI_Allgatherv (senddattab, (int) sendcntnbr, sendtypval,
                            recvdattab, (const int * const) recvcnttab, (const int * const) recvdsptab,
                            recvtypval, comm));

  MPI_Comm_size (comm, &procglbnbr);
  if (memAllocGroup ((void **) (void *)
                     &ircvcnttab, (size_t) (procglbnbr * sizeof (int)),
                     &ircvdsptab, (size_t) (procglbnbr * sizeof (int)), NULL) == NULL) {
    errorPrint ("commAllgatherv: out of memory");
    return     (MPI_ERR_OTHER);
  }

  recvdatptr = recvdattab;
  if (commConvert (recvcnttab, recvdsptab, procglbnbr, ircvcnttab, ircvdsptab, recvtypval, &recvdatptr) != 0) {
    errorPrint ("commAllgatherv: communication indices out of range");
    memFree    (ircvcnttab);
    return     (MPI_ERR_ARG);
  }

  o = MPI_Allgatherv (senddattab, sendcntnbr, sendtypval,
                      recvdatptr, ircvcnttab, ircvdsptab, recvtypval, comm);

  memFree (ircvcnttab);

  return (o);
}

/*
**
*/

int
commGatherv (
void * const                senddattab,
const Gnum                  sendcntnbr,
MPI_Datatype                sendtypval,
void * const                recvdattab,
const Gnum * const          recvcnttab,
const Gnum * const          recvdsptab,
MPI_Datatype                recvtypval,
const int                   rootnum,
MPI_Comm                    comm)
{
  void *              recvdatptr;
  int                 isndcntnbr;
  int * restrict      ircvcnttab;
  int * restrict      ircvdsptab;
  int                 proclocnum;
  int                 o;

  if (sizeof (Gnum) == sizeof (int))              /* If no integer size issue, directly call the MPI routine */
    return (MPI_Gatherv (senddattab, (int) sendcntnbr, sendtypval,
                         recvdattab, (const int * const) recvcnttab, (const int * const) recvdsptab,
                         recvtypval, rootnum, comm));

  MPI_Comm_rank (comm, &proclocnum);

  recvdatptr = recvdattab;
  ircvcnttab = NULL;
  o = MPI_ERR_ARG;                                /* Assume a parameter overflow error */

  if (rootnum == proclocnum) {
    int                 procglbnbr;

    MPI_Comm_size (comm, &procglbnbr);
    if (memAllocGroup ((void **) (void *)
                       &ircvcnttab, (size_t) (procglbnbr * sizeof (int)),
                       &ircvdsptab, (size_t) (procglbnbr * sizeof (int)), NULL) == NULL) {
      errorPrint ("commGatherv: out of memory");
      return     (MPI_ERR_OTHER);
    }

    if (commConvert (recvcnttab, recvdsptab, procglbnbr, ircvcnttab, ircvdsptab, recvtypval, &recvdatptr) != 0) {
      errorPrint ("commGatherv: communication indices out of range (1)");
      goto fail;
    }
  }

  isndcntnbr = (int) sendcntnbr;
  if ((Gnum) isndcntnbr != sendcntnbr) {
    errorPrint ("commGatherv: communication indices out of range (2)");
    goto fail;
  }

  o = MPI_Gatherv (senddattab, isndcntnbr, sendtypval,
                   recvdatptr, ircvcnttab, ircvdsptab, recvtypval, rootnum, comm);

fail:
  if (ircvcnttab != NULL)
    memFree (ircvcnttab);

  return (o);
}

/*
**
*/

int
commScatterv (
void * const                senddattab,
const Gnum * const          sendcnttab,
const Gnum * const          senddsptab,
MPI_Datatype                sendtypval,
void * const                recvdattab,
const Gnum                  recvcntnbr,
MPI_Datatype                recvtypval,
const int                   rootnum,
MPI_Comm                    comm)
{
  void *              senddatptr;
  int                 ircvcntnbr;
  int * restrict      isndcnttab;
  int * restrict      isnddsptab;
  int                 proclocnum;
  int                 o;

  if (sizeof (Gnum) == sizeof (int))              /* If no integer size issue, directly call the MPI routine */
    return (MPI_Scatterv (senddattab, (const int * const) sendcnttab, (const int * const) senddsptab, sendtypval,
                          recvdattab, (int) recvcntnbr,
                          recvtypval, rootnum, comm));

  MPI_Comm_rank (comm, &proclocnum);

  senddatptr = senddattab;
  isndcnttab = NULL;
  o = MPI_ERR_ARG;                                /* Assume a parameter overflow error */

  if (rootnum == proclocnum) {
    int                 procglbnbr;

    MPI_Comm_size (comm, &procglbnbr);
    if (memAllocGroup ((void **) (void *)
                       &isndcnttab, (size_t) (procglbnbr * sizeof (int)),
                       &isnddsptab, (size_t) (procglbnbr * sizeof (int)), NULL) == NULL) {
      errorPrint ("commScatterv: out of memory");
      return     (MPI_ERR_OTHER);
    }

    if (commConvert (sendcnttab, senddsptab, procglbnbr, isndcnttab, isnddsptab, sendtypval, &senddatptr) != 0) {
      errorPrint ("commScatterv: communication indices out of range (1)");
      goto fail;
    }
  }

  ircvcntnbr = (int) recvcntnbr;
  if ((Gnum) ircvcntnbr != recvcntnbr) {
    errorPrint ("commScatterv: communication indices out of range (2)");
    goto fail;
  }

  o = MPI_Scatterv (senddatptr, isndcnttab, isnddsptab, sendtypval,
                    recvdattab, ircvcntnbr, recvtypval, rootnum, comm);

fail:
  if (isndcnttab != NULL)
    memFree (isndcnttab);

  return (o);
}
