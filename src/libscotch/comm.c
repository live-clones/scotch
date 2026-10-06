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
/**                Clement BARTHELEMY                      **/
/**                                                        **/
/**   FUNCTION   : This module contains the large size     **/
/**                communication handling routines.        **/
/**                                                        **/
/**    DATES     : # Version 5.1  : from : 30 jul 2010     **/
/**                                 to   : 30 jul 2010     **/
/**                # Version 7.0  : from : 19 jan 2023     **/
/**                                 to   : 26 dec 2026     **/
/**                # Version 7.1  : from : 02 oct 2026     **/
/**                                 to   : 01 dec 2026     **/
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

/*
**
*/

static
int
commConvertDsp (
const Cnum * const          commdsptab,
CommDsp * const             commdsxtab,
int                         commdspsiz)
{
  int                 commnum;

  for (commnum = 0; commnum < commdspsiz; commnum ++) {
    commdsxtab[commnum] = (CommDsp) commdsptab[commnum];
    if ((Cnum) commdsxtab[commnum] != commdsptab[commnum])
      return (1);
  }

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
  CommDsp *           recvdsxtab;
  int                 procglbnbr;
  int                 cheklocval;
  int                 chekglbval;

  if (sizeof (Cnum) == sizeof (CommDsp))          /* If no integer size issue, call the MPI routine directly */
    return (COMM_ALLGATHERV (senddattab, sendcntnbr, sendtypval,
                             recvdattab, recvcnttab, (CommDsp *) recvdsptab, recvtypval, comm));

  MPI_Comm_size (comm, &procglbnbr);
  if ((recvdsxtab = memAlloc (procglbnbr * sizeof (CommDsp))) == NULL) {
    errorPrint ("commAllgatherv: out of memory");
    cheklocval = MPI_ERR_NO_MEM;
    goto fail;
  }
  if (commConvertDsp (recvdsptab, recvdsxtab, procglbnbr) != 0) {
    errorPrint ("commAllgatherv: communication indices out of range");
    cheklocval = MPI_ERR_ARG;
    goto fail;
  }

  cheklocval = MPI_SUCCESS;                       /* Everything went well */
fail:
#ifdef SCOTCH_DEBUG_COMM1
  if ((cheklocval = MPI_Allreduce (&cheklocval, &chekglbval, 1, MPI_INT, MPI_MAX, comm)) != MPI_SUCCESS) {
    errorPrint ("commAllgatherv: communication error");
    chekglbval = cheklocval;
  }
#else /* SCOTCH_DEBUG_COMM1 */
  chekglbval = cheklocval;                        /* Fake collective communication */
#endif /* SCOTCH_DEBUG_COMM1 */
  if (chekglbval != MPI_SUCCESS)
    goto end;

  chekglbval = COMM_ALLGATHERV (senddattab, sendcntnbr, sendtypval,
                                recvdattab, recvcnttab, recvdsxtab, recvtypval, comm);

end:
  memFree (recvdsxtab);

  return (chekglbval);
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
  CommDsp * restrict  senddsxtab;
  CommDsp * restrict  recvdsxtab;
  int                 procglbnbr;
  int                 cheklocval;
  int                 chekglbval;

  if (sizeof (Cnum) == sizeof (CommDsp))          /* If no integer size issue, directly call the MPI routine */
    return (COMM_ALLTOALLV (senddattab, sendcnttab, (CommDsp *) senddsptab, sendtypval,
                            recvdattab, recvcnttab, (CommDsp *) recvdsptab, recvtypval,
                            comm));

  MPI_Comm_size (comm, &procglbnbr);
  if (memAllocGroup ((void **) (void *)
                     &senddsxtab, (size_t) (procglbnbr * sizeof (CommDsp)),
                     &recvdsxtab, (size_t) (procglbnbr * sizeof (CommDsp)), NULL) == NULL) {
    errorPrint ("commAlltoallv: out of memory");
    cheklocval = MPI_ERR_NO_MEM;
    goto fail;
  }

  if (commConvertDsp (senddsptab, senddsxtab, procglbnbr) != 0) {
    errorPrint ("commAlltoallv: communication indices out of range (1)");
    cheklocval = MPI_ERR_ARG;
    goto fail;
  }
  else if (commConvertDsp (recvdsptab, recvdsxtab, procglbnbr) != 0) {
    errorPrint ("commAlltoallv: communication indices out of range (2)");
    cheklocval = MPI_ERR_ARG;
    goto fail;
  }

  cheklocval = MPI_SUCCESS;                       /* Everything went well */
fail:
#ifdef SCOTCH_DEBUG_COMM1
  if ((cheklocval = MPI_Allreduce (&cheklocval, &chekglbval, 1, MPI_INT, MPI_MAX, comm)) != MPI_SUCCESS) {
    errorPrint ("commAlltoallv: communication error");
    chekglbval = cheklocval;
  }
#else /* SCOTCH_DEBUG_COMM1 */
  chekglbval = cheklocval;                        /* Fake collective communication */
#endif /* SCOTCH_DEBUG_COMM1 */
  if (chekglbval != MPI_SUCCESS)
    goto end;

  chekglbval = COMM_ALLTOALLV (senddattab, sendcnttab, senddsxtab, sendtypval,
                               recvdattab, recvcnttab, recvdsxtab, recvtypval, comm);

end:
  memFree (senddsxtab);

  return (chekglbval);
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
  CommDsp *           recvdsxtab;
  int                 proclocnum;
  int                 cheklocval;
  int                 chekglbval;

  if (sizeof (Cnum) == sizeof (CommDsp))          /* If no integer size issue, call the MPI routine directly */
    return (COMM_GATHERV (senddattab, sendcntnbr, sendtypval,
                          recvdattab, recvcnttab, (CommDsp *) recvdsptab, recvtypval, rootnum, comm));

  MPI_Comm_rank (comm, &proclocnum);

  recvdsxtab = NULL;

  if (rootnum == proclocnum) {
    int                 procglbnbr;

    MPI_Comm_size (comm, &procglbnbr);
    if ((recvdsxtab = memAlloc (procglbnbr * sizeof (CommDsp))) == NULL) {
      errorPrint ("commGatherv: out of memory");
      cheklocval = MPI_ERR_NO_MEM;
      goto fail;
    }

    if (commConvertDsp (recvdsptab, recvdsxtab, procglbnbr) != 0) {
      errorPrint ("commGatherv: communication indices out of range");
      cheklocval = MPI_ERR_ARG;
      goto fail;
    }
  }

  cheklocval = MPI_SUCCESS;                       /* Everything went well */
fail:
#ifdef SCOTCH_DEBUG_COMM1
  if ((cheklocval = MPI_Allreduce (&cheklocval, &chekglbval, 1, MPI_INT, MPI_MAX, comm)) != MPI_SUCCESS) {
    errorPrint ("commGatherv: communication error");
    chekglbval = cheklocval;
  }
#else /* SCOTCH_DEBUG_COMM1 */
  chekglbval = cheklocval;                        /* Fake collective communication */
#endif /* SCOTCH_DEBUG_COMM1 */
  if (chekglbval != MPI_SUCCESS)
    goto end;

  chekglbval = COMM_GATHERV (senddattab, sendcntnbr, sendtypval,
                             recvdattab, recvcnttab, recvdsxtab, recvtypval, rootnum, comm);

end:
  if (recvdsxtab != NULL)
    memFree (recvdsxtab);

  return (chekglbval);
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
  return (COMM_GETCOUNT (statptr, typeval, recvcntptr));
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
  CommDsp * restrict  senddsxtab;
  CommDsp * restrict  recvdsxtab;
  int                 procglbnbr;
  int                 cheklocval;
  int                 chekglbval;

  if (sizeof (Cnum) == sizeof (CommDsp))          /* If no integer size issue, directly call the MPI routine */
    return (COMM_IALLTOALLV (senddattab, sendcnttab, (CommDsp *) senddsptab, sendtypval,
                             recvdattab, recvcnttab, (CommDsp *) recvdsptab, recvtypval,
                             comm, requptr));

  MPI_Comm_size (comm, &procglbnbr);
  if (memAllocGroup ((void **) (void *)
                     &senddsxtab, (size_t) (procglbnbr * sizeof (CommDsp)),
                     &recvdsxtab, (size_t) (procglbnbr * sizeof (CommDsp)), NULL) == NULL) {
    errorPrint ("commIalltoallv: out of memory");
    cheklocval = MPI_ERR_NO_MEM;
    goto fail;
  }

  if (commConvertDsp (senddsptab, senddsxtab, procglbnbr) != 0) {
    errorPrint ("commIalltoallv: communication indices out of range (1)");
    cheklocval = MPI_ERR_ARG;
    goto fail;
  }
  else if (commConvertDsp (recvdsptab, recvdsxtab, procglbnbr) != 0) {
    errorPrint ("commIalltoallv: communication indices out of range (2)");
    cheklocval = MPI_ERR_ARG;
    goto fail;
  }

  cheklocval = MPI_SUCCESS;                       /* Everything went well */
fail:
#ifdef SCOTCH_DEBUG_COMM1
  if ((cheklocval = MPI_Allreduce (&cheklocval, &chekglbval, 1, MPI_INT, MPI_MAX, comm)) != MPI_SUCCESS) {
    errorPrint ("commIalltoallv: communication error");
    chekglbval = cheklocval;
  }
#else /* SCOTCH_DEBUG_COMM1 */
  chekglbval = cheklocval;                        /* Fake collective communication */
#endif /* SCOTCH_DEBUG_COMM1 */
  if (chekglbval != MPI_SUCCESS)
    goto end;

  chekglbval = COMM_IALLTOALLV (senddattab, sendcnttab, senddsxtab, sendtypval,
                                recvdattab, recvcnttab, recvdsxtab, recvtypval, comm, requptr);

end:
  memFree (senddsxtab);

  return (chekglbval);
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
  return (COMM_IRECV (recvdattab, recvcntnbr, recvtypval, procrcvnum, recvtagval, comm, requptr));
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
  return (COMM_ISEND (senddattab, sendcntnbr, sendtypval, procdstnum, sendtagval, comm, requptr));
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
  return (COMM_RECVINIT (recvdattab, recvcntnbr, recvtypval, procrcvnum, recvtagval, comm, requptr));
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
  CommDsp * restrict  senddsxtab;
  int                 proclocnum;
  int                 cheklocval;
  int                 chekglbval;

  if (sizeof (Cnum) == sizeof (CommDsp))          /* If no integer size issue, directly call the MPI routine */
    return (COMM_SCATTERV (senddattab, sendcnttab, (CommDsp *) senddsptab, sendtypval,
                           recvdattab, recvcntnbr, recvtypval, rootnum, comm));

  MPI_Comm_rank (comm, &proclocnum);

  senddsxtab = NULL;

  if (rootnum == proclocnum) {
    int                 procglbnbr;

    MPI_Comm_size (comm, &procglbnbr);
    if ((senddsxtab = memAlloc (procglbnbr * sizeof (CommDsp))) == NULL) {
      errorPrint ("commScatterv: out of memory");
      cheklocval = MPI_ERR_NO_MEM;
      goto fail;
    }

    if (commConvertDsp (senddsptab, senddsxtab, procglbnbr) != 0) {
      errorPrint ("commScatterv: communication indices out of range");
      cheklocval = MPI_ERR_ARG;
      goto fail;
    }
  }

  cheklocval = MPI_SUCCESS;                       /* Everything went well */
fail:
#ifdef SCOTCH_DEBUG_COMM1
  if ((cheklocval = MPI_Allreduce (&cheklocval, &chekglbval, 1, MPI_INT, MPI_MAX, comm)) != MPI_SUCCESS) {
    errorPrint ("commScatterv: communication error");
    chekglbval = cheklocval;
  }
#else /* SCOTCH_DEBUG_COMM1 */
  chekglbval = cheklocval;                        /* Fake collective communication */
#endif /* SCOTCH_DEBUG_COMM1 */
  if (chekglbval != MPI_SUCCESS)
    goto end;

  chekglbval = COMM_SCATTERV (senddattab, sendcnttab, senddsxtab, sendtypval,
                              recvdattab, recvcntnbr, recvtypval, rootnum, comm);

end:
  if (senddsxtab != NULL)
    memFree (senddsxtab);

  return (chekglbval);
}
