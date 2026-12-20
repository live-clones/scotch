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
/**                # Version 7.1  : from : 02 oct 2026     **/
/**                                 to   : 03 oct 2026     **/
/**                                                        **/
/************************************************************/

/*
** The defines and includes.
*/

#define SCOTCH_COMM

#include "module.h"
#include "common.h"
#include "comm.h"

#if ((! defined COMMON_MPI_COMM_INT) && (INTVALMAX > INT_MAX) && (MPI_VERSION >= 4))
#define COMM_ALLGATHERV             MPI_Allgatherv_c
#define COMM_ALLTOALLV              MPI_Alltoallv_c
#define COMM_BCAST                  MPI_Bcast_c
#define COMM_GATHERV                MPI_Gatherv_c
#define COMM_GETCOUNT               MPI_Get_count_c
#define COMM_IALLTOALLV             MPI_Ialltoallv_c
#define COMM_IRECV                  MPI_Irecv_c
#define COMM_ISEND                  MPI_Isend_c
#define COMM_RECVINIT               MPI_Recv_init_c
#define COMM_SCATTERV               MPI_Scatterv_c
#else /* ((! defined COMMON_MPI_COMM_INT) && (INTVALMAX > INT_MAX) && (MPI_VERSION >= 4)) */
#define COMM_ALLGATHERV             MPI_Allgatherv
#define COMM_ALLTOALLV              MPI_Alltoallv
#define COMM_BCAST                  MPI_Bcast
#define COMM_GATHERV                MPI_Gatherv
#define COMM_GETCOUNT               MPI_Get_count
#define COMM_IALLTOALLV             MPI_Ialltoallv
#define COMM_IRECV                  MPI_Irecv
#define COMM_ISEND                  MPI_Isend
#define COMM_RECVINIT               MPI_Recv_init
#define COMM_SCATTERV               MPI_Scatterv
#endif /* ((! defined COMMON_MPI_COMM_INT) && (INTVALMAX > INT_MAX) && (MPI_VERSION >= 4)) */

typedef COMM_MPI_CNT        CommCnt;
typedef COMM_MPI_DSP        CommDsp;

/************************************/
/*                                  */
/* These routines handle large-size */
/* communications.                  */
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
const Cnum * const          datacnttab,
const Cnum * const          datadsptab,
const int                   procglbnbr,
int * const                 idatcnttab,
int * const                 idatdsptab,
MPI_Datatype                typeval,
void ** const               datptr)
{
  MPI_Aint            typelbval;
  MPI_Aint            typeextval;
  Cnum                idatdspmin;
  int                 procnum;

  for (procnum = 1, idatdspmin = datadsptab[0]; procnum < procglbnbr; procnum ++) {
    if (datadsptab[procnum] < idatdspmin)
      idatdspmin = datadsptab[procnum];
  }

  for (procnum = 0; procnum < procglbnbr; procnum ++) {
    idatcnttab[procnum] = (int) datacnttab[procnum];
    idatdsptab[procnum] = (int) (datadsptab[procnum] - idatdspmin);
    if (((Cnum) idatcnttab[procnum] != datacnttab[procnum]) ||
        ((Cnum) idatdsptab[procnum] != (datadsptab[procnum] - idatdspmin)))
      return (1);
  }

  MPI_Type_get_extent (typeval, &typelbval, &typeextval);
  *datptr = (void *) ((byte *) *datptr + idatdspmin * (Cnum) typeextval);

  return (0);
}

/*
**
*/

int
commAllgatherv (
void * const                senddattab,
const Cnum                  sendcntnbr,
MPI_Datatype                sendtypval,
void * const                recvdattab,
const Cnum * const          recvcnttab,
const Cnum * const          recvdsptab,
MPI_Datatype                recvtypval,
MPI_Comm                    comm)
{
  void *              recvdatptr;
  int * restrict      ircvcnttab;
  int * restrict      ircvdsptab;
  int                 procglbnbr;
  int                 o;

  if (sizeof (Cnum) == sizeof (int))              /* If no integer size issue, directly call the MPI routine */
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
commAlltoallv (
void * const                senddattab,
const Cnum * const          sendcnttab,
const Cnum * const          senddsptab,
MPI_Datatype                sendtypval,
void * const                recvdattab,
const Cnum * const          recvcnttab,
const Cnum * const          recvdsptab,
MPI_Datatype                recvtypval,
MPI_Comm                    comm)
{
  int * restrict      isndcnttab;
  int * restrict      isnddsptab;
  int * restrict      ircvcnttab;
  int * restrict      ircvdsptab;
  int                 procglbnbr;
  int                 procnum;
  int                 o;

  if (sizeof (Cnum) == sizeof (int))              /* If no integer size issue, directly call the MPI routine */
    return (MPI_Alltoallv (senddattab, (const int * const) sendcnttab, (const int * const) senddsptab, sendtypval,
                           recvdattab, (const int * const) recvcnttab, (const int * const) recvdsptab, recvtypval,
                           comm));

  MPI_Comm_size (comm, &procglbnbr);
  if (memAllocGroup ((void **) (void *)
                     &isndcnttab, (size_t) (procglbnbr * sizeof (int)),
                     &isnddsptab, (size_t) (procglbnbr * sizeof (int)),
                     &ircvcnttab, (size_t) (procglbnbr * sizeof (int)),
                     &ircvdsptab, (size_t) (procglbnbr * sizeof (int)), NULL) == NULL) {
    errorPrint ("commAlltoallv: out of memory");
    return     (MPI_ERR_OTHER);
  }

  for (procnum = 0; procnum < procglbnbr; procnum ++) {
    isndcnttab[procnum] = (int) sendcnttab[procnum];
    isnddsptab[procnum] = (int) senddsptab[procnum];
    ircvcnttab[procnum] = (int) recvcnttab[procnum];
    ircvdsptab[procnum] = (int) recvdsptab[procnum];
    if (((Gnum) isndcnttab[procnum] != sendcnttab[procnum]) ||
        ((Gnum) isnddsptab[procnum] != senddsptab[procnum]) ||
        ((Gnum) ircvcnttab[procnum] != recvcnttab[procnum]) ||
        ((Gnum) ircvdsptab[procnum] != recvdsptab[procnum])) {
      errorPrint ("commAlltoallv: communication indices out of range");
      memFree    (isndcnttab);
      return     (MPI_ERR_ARG);
    }
  }

  o = MPI_Alltoallv (senddattab, isndcnttab, isnddsptab, sendtypval,
                     recvdattab, ircvcnttab, ircvdsptab, recvtypval, comm);

  memFree (isndcnttab);

  return (o);
}

/*
**
*/

int
commBcast (
void * const                datatab,
const Cnum                  datanbr,
MPI_Datatype                typeval,
const int                   rootnum,
MPI_Comm                    comm)
{
  return (COMM_BCAST (datatab, datanbr, typeval, rootnum, comm));
}

/*
**
*/

int
commGatherv (
void * const                senddattab,
const Cnum                  sendcntnbr,
MPI_Datatype                sendtypval,
void * const                recvdattab,
const Cnum * const          recvcnttab,
const Cnum * const          recvdsptab,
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

  if (sizeof (Cnum) == sizeof (int))              /* If no integer size issue, directly call the MPI routine */
    return (MPI_Gatherv (senddattab, sendcntnbr, sendtypval,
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
commGetcount (
const MPI_Status * const    statptr,
MPI_Datatype                typeval,
Cnum * restrict const       recvcntptr)
{
  int                 ircvcntnbr;
  int                 o;

  o = MPI_Get_count (statptr, typeval, &ircvcntnbr);
  *recvcntptr = (Cnum) ircvcntnbr;
  return (o);
}

/*
**
*/

int
commIalltoallv (
void * const                senddattab,
const Cnum * const          sendcnttab,
const Cnum * const          senddsptab,
MPI_Datatype                sendtypval,
void * const                recvdattab,
const Cnum * const          recvcnttab,
const Cnum * const          recvdsptab,
MPI_Datatype                recvtypval,
MPI_Comm                    comm,
MPI_Request * const         requptr)
{
  int * restrict      isndcnttab;
  int * restrict      isnddsptab;
  int * restrict      ircvcnttab;
  int * restrict      ircvdsptab;
  int                 procglbnbr;
  int                 procnum;
  int                 o;

  if (sizeof (Cnum) == sizeof (int))              /* If no integer size issue, directly call the MPI routine */
    return (MPI_Ialltoallv (senddattab, (const int * const) sendcnttab, (const int * const) senddsptab, sendtypval,
                            recvdattab, (const int * const) recvcnttab, (const int * const) recvdsptab, recvtypval,
                            comm, requptr));

  MPI_Comm_size (comm, &procglbnbr);
  if (memAllocGroup ((void **) (void *)
                     &isndcnttab, (size_t) (procglbnbr * sizeof (int)),
                     &isnddsptab, (size_t) (procglbnbr * sizeof (int)),
                     &ircvcnttab, (size_t) (procglbnbr * sizeof (int)),
                     &ircvdsptab, (size_t) (procglbnbr * sizeof (int)), NULL) == NULL) {
    errorPrint ("commIalltoallv: out of memory");
    return     (MPI_ERR_OTHER);
  }

  for (procnum = 0; procnum < procglbnbr; procnum ++) {
    isndcnttab[procnum] = (int) sendcnttab[procnum];
    isnddsptab[procnum] = (int) senddsptab[procnum];
    ircvcnttab[procnum] = (int) recvcnttab[procnum];
    ircvdsptab[procnum] = (int) recvdsptab[procnum];
    if (((Gnum) isndcnttab[procnum] != sendcnttab[procnum]) ||
        ((Gnum) isnddsptab[procnum] != senddsptab[procnum]) ||
        ((Gnum) ircvcnttab[procnum] != recvcnttab[procnum]) ||
        ((Gnum) ircvdsptab[procnum] != recvdsptab[procnum])) {
      errorPrint ("commAlltoallv: communication indices out of range");
      memFree    (isndcnttab);
      return     (MPI_ERR_ARG);
    }
  }

  o = MPI_Ialltoallv (senddattab, isndcnttab, isnddsptab, sendtypval,
                      recvdattab, ircvcnttab, ircvdsptab, recvtypval, comm, requptr);

  memFree (isndcnttab);

  return (o);
}

/*
**
*/

int
commIrecv (
void * const                recvdattab,
const Cnum                  recvcntnbr,
MPI_Datatype                recvtypval,
const int                   procrcvnum,
const int                   recvtagval,
MPI_Comm                    comm,
MPI_Request * const         requptr)
{
  int                 ircvcntnbr;

  ircvcntnbr = (int) recvcntnbr;
  return (MPI_Irecv (recvdattab, ircvcntnbr, recvtypval, procrcvnum, recvtagval, comm, requptr));
}

/*
**
*/

int
commIsend (
void * const                senddattab,
const Cnum                  sendcntnbr,
MPI_Datatype                sendtypval,
const int                   procdstnum,
const int                   sendtagval,
MPI_Comm                    comm,
MPI_Request * const         requptr)
{
  int                 isndcntnbr;

  isndcntnbr = (int) sendcntnbr;
  return (MPI_Isend (senddattab, isndcntnbr, sendtypval, procdstnum, sendtagval, comm, requptr));
}

/*
**
*/

int
commRecvinit (
void * const                recvdattab,
const Cnum                  recvcntnbr,
MPI_Datatype                recvtypval,
const int                   procrcvnum,
const int                   recvtagval,
MPI_Comm                    comm,
MPI_Request * const         requptr)
{
  int                 ircvcntnbr;

  ircvcntnbr = (int) recvcntnbr;
  return (MPI_Recv_init (recvdattab, ircvcntnbr, recvtypval, procrcvnum, recvtagval, comm, requptr));
}

/*
**
*/

int
commScatterv (
void * const                senddattab,
const Cnum * const          sendcnttab,
const Cnum * const          senddsptab,
MPI_Datatype                sendtypval,
void * const                recvdattab,
const Cnum                  recvcntnbr,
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

  if (sizeof (Cnum) == sizeof (int))              /* If no integer size issue, directly call the MPI routine */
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
