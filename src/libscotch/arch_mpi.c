/* Copyright 2018,2026 IPB, Universite de Bordeaux, INRIA & CNRS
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
/**   NAME       : arch_mpi.c                              **/
/**                                                        **/
/**   AUTHOR     : Francois PELLEGRINI                     **/
/**                                                        **/
/**   FUNCTION   : This module handles the MPI-related     **/
/**                generic target architecture functions.  **/
/**                                                        **/
/**   DATES      : # Version 7.0  : from : 18 feb 2018     **/
/**                                 to   : 27 dec 2026     **/
/**                # Version 7.1  : from : 27 dec 2026     **/
/**                                 to   : 27 dec 2026     **/
/**                                                        **/
/************************************************************/

/*
**  The defines and includes.
*/

#define ARCH_MPI

#include "module.h"
#include "common.h"
#include "comm.h"
#include "graph.h"
#include "arch.h"
#include "arch_mpi.h"
#include "arch_cmplt_mpi.h"
#include "arch_cmpltw_mpi.h"
#include "arch_deco_mpi.h"
#include "arch_deco2_mpi.h"
#include "arch_dist_mpi.h"
#include "arch_hcub_mpi.h"
#include "arch_mesh_mpi.h"
#include "arch_sub_mpi.h"
#include "arch_tleaf_mpi.h"
#include "arch_torus_mpi.h"
#include "arch_vcmplt_mpi.h"
#include "arch_vhcub_mpi.h"

/*
**  The static definitions.
*/

static const ArchMpiClass   archMpiClassTab[] = { ARCHMPICLASSBLOCK (Cmplt),
                                                  ARCHMPICLASSBLOCK (Cmpltw),
                                                  ARCHMPICLASSBLOCK (Deco),
                                                  ARCHMPICLASSBLOCK (Deco2), /* Hidden, type-2 decomposition-defined architecture */
                                                  ARCHMPICLASSBLOCK (Dist),
                                                  ARCHMPICLASSBLOCK (Hcub),
                                                  ARCHMPICLASSBLOCK (Tleaf),
                                                  ARCHMPICLASSBLOCK (Ltleaf),
                                                  ARCHMPICLASSBLOCK (Mesh2),
#ifdef SCOTCH_DEBUG_ARCH3
                                                  ARCHMPICLASSBLOCK (Mesh2o),
                                                  ARCHMPICLASSBLOCK (Mesh2u),
#endif /* SCOTCH_DEBUG_ARCH3 */
                                                  ARCHMPICLASSBLOCK (Mesh3),
                                                  ARCHMPICLASSBLOCK (MeshX),
                                                  ARCHMPICLASSBLOCK (Sub),
                                                  ARCHMPICLASSBLOCK (Torus2),
                                                  ARCHMPICLASSBLOCK (Torus3),
                                                  ARCHMPICLASSBLOCK (TorusX),
                                                  ARCHMPICLASSBLOCK (Vcmplt),
                                                  ARCHMPICLASSBLOCK (Vhcub),
                                                  ARCHMPICLASSBLOCKNULL };

/****************************************/
/*                                      */
/* These are the entry points for the   */
/* MPI-related generic domain routines. */
/*                                      */
/****************************************/

/* This routine creates a MPI datatype for the
** domain of the given target architecture.
** It returns:
** - 0   : MPI type has been created and commited.
** - !0  : on error.
*/

int
archDomMpiType (
const Arch * restrict const   archptr,
MPI_Datatype * restrict const typeptr)
{
  MPI_Datatype        typedat;
  int                 o;

  o = archMpiClassTab [archClassNum (archptr->clasptr)].domMpiType (&archptr->data, &typedat); /* Get base datatype */
  if (o == 0) {
    if ((MPI_Type_create_resized (typedat, 0, sizeof (ArchDom), typeptr) != MPI_SUCCESS) ||
        (MPI_Type_commit (typeptr) != MPI_SUCCESS))
      o = 1;
  }
  MPI_Type_free (&typedat);                       /* Free intermediate datatype */

  return (o);
}

/* This routine creates a MPI datatype of
** a domain comprising a given number of
** consecutive Anum's.
** It returns:
** - 0   : MPI type has been created and commited.
** - !0  : on error.
*/

int
archDomMpiTypeAnum (
int                         anumnbr,
MPI_Datatype * const        typeptr)
{
  return ((MPI_Type_contiguous (anumnbr, ANUM_MPI, typeptr) == MPI_SUCCESS) ? 0 : 1); /* Created MPI types have to be committed */
}

/* This routine loads a target architecture
** from the stream held by a single root
** process. The root reads the whole stream
** and broadcasts its contents, from which
** every process loads the architecture.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

static
int
archLoadMpiCent (
Arch * restrict const       archptr,              /*+ Architecture to load            +*/
FILE * const                stream,               /*+ Stream of root process, or NULL +*/
const int                   protnum,              /*+ Rank of root process            +*/
MPI_Comm                    proccomm)             /*+ Communicator                    +*/
{
  FILE *              tempptr;                    /* Temporary stream for architecture data */
  byte *              bufftab;                    /* Buffer for architecture data           */
  Cnum                buffnbr;                    /* Size of data, or -1 if root failed     */
  int                 proclocnum;
  int                 o;

  if (MPI_Comm_rank (proccomm, &proclocnum) != MPI_SUCCESS) {
    errorPrint ("archLoadMpiCent: communication error (1)");
    return (1);
  }

  bufftab = NULL;
  buffnbr = 0;
  if (proclocnum == protnum) {                    /* Root reads whole (possibly decompressed) stream */
    size_t              buffmax;
    size_t              buffsiz;
    size_t              readnbr;

    buffsiz = 0;
    buffmax = ARCHLOADMPIBUFFINC;
    if ((bufftab = memAlloc (buffmax)) == NULL) {
      errorPrint ("archLoadMpiCent: out of memory (1)");
      buffnbr = -1;
    }
    else {
      do {
        if (buffsiz == buffmax) {                 /* If buffer full, enlarge it */
          byte *              bufftmp;

          buffmax += ARCHLOADMPIBUFFINC;
          if ((bufftmp = memRealloc (bufftab, buffmax)) == NULL) {
            errorPrint ("archLoadMpiCent: out of memory (2)");
            buffnbr = -1;
            break;
          }
          bufftab = bufftmp;
        }
        readnbr  = fread (bufftab + buffsiz, 1, buffmax - buffsiz, stream);
        buffsiz += readnbr;
      } while (readnbr > 0);

      if (buffnbr == 0) {                         /* If no error yet */
        if (ferror (stream)) {
          errorPrint ("archLoadMpiCent: cannot read stream");
          buffnbr = -1;
        }
        else if (buffsiz > (size_t) CNUMMAX) {
          errorPrint ("archLoadMpiCent: stream too large");
          buffnbr = -1;
        }
        else
          buffnbr = (Cnum) buffsiz;
      }
    }
  }

  if (MPI_Bcast (&buffnbr, 1, CNUM_MPI, protnum, proccomm) != MPI_SUCCESS) { /* Error flag of root is carried by data size */
    errorPrint ("archLoadMpiCent: communication error (2)");
    buffnbr = -1;
  }
  if (buffnbr < 0) {                              /* If root failed or communication error */
    if (bufftab != NULL)
      memFree (bufftab);
    return (1);
  }

  if ((proclocnum != protnum) &&
      ((bufftab = memAlloc ((size_t) buffnbr)) == NULL)) {
    errorPrint ("archLoadMpiCent: out of memory (3)");
    return (1);
  }

  if (commBcast (bufftab, buffnbr, MPI_BYTE, protnum, proccomm) != MPI_SUCCESS) { /* Broadcast architecture data */
    errorPrint ("archLoadMpiCent: communication error (3)");
    memFree    (bufftab);
    return (1);
  }

  if ((tempptr = tmpfile ()) == NULL) {           /* Every process reads architecture from a local copy */
    errorPrint ("archLoadMpiCent: cannot create temporary stream");
    memFree    (bufftab);
    return (1);
  }
  if (fwrite (bufftab, 1, (size_t) buffnbr, tempptr) != (size_t) buffnbr) {
    errorPrint ("archLoadMpiCent: cannot write temporary stream");
    memFree    (bufftab);
    fclose     (tempptr);
    return (1);
  }
  memFree (bufftab);
  rewind  (tempptr);

  o = archLoad (archptr, tempptr);                /* Read target architecture */
  fclose (tempptr);

  return (o);
}

/* This routine loads a target architecture
** from the streams held by all processes,
** and checks that all processes loaded the
** same architecture, by comparing the CRCs
** of the type name and of the first domain,
** with its size and weight.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

static
int
archLoadMpiMulti (
Arch * restrict const       archptr,              /*+ Architecture to load +*/
FILE * const                stream,               /*+ Stream of process    +*/
MPI_Comm                    proccomm)             /*+ Communicator         +*/
{
  int64_t             reduloctab[3];
  int64_t             reduglbtab[3];

  reduloctab[0] =                                 /* Assume everything will be all right */
  reduloctab[1] =
  reduloctab[2] = 0;
  if (archLoad (archptr, stream) != 0)            /* Error message is printed by archLoad() */
    reduloctab[0] = 1;
  else {
    ArchDom             domndat;
    const char *        nameptr;
    Anum                domntab[2];
    UINT32              crcval;

    memSet (&domndat, 0, sizeof (ArchDom));       /* Domain data is a union: unused bytes must be the same for all */
    if (archDomFrst (archptr, &domndat) != 0) {
      errorPrint ("archLoadMpiMulti: cannot compute first domain");
      reduloctab[0] = 1;
    }
    else {
      nameptr    = archName    (archptr);
      domntab[0] = archDomSize (archptr, &domndat);
      domntab[1] = archDomWght (archptr, &domndat);
      crcval = memCrc (nameptr, strlen (nameptr), 0);
      crcval = memCrc (&domndat, sizeof (ArchDom), crcval);
      crcval = memCrc (domntab, 2 * sizeof (Anum), crcval);
      reduloctab[1] =   (int64_t) crcval;
      reduloctab[2] = - (int64_t) crcval;
    }
  }

  if (MPI_Allreduce (reduloctab, reduglbtab, 3, MPI_INT64_T, MPI_MAX, proccomm) != MPI_SUCCESS) { /* Error flag is carried by CRC check */
    errorPrint ("archLoadMpiMulti: communication error");
    return (1);
  }
  if (reduglbtab[0] != 0)                         /* If some process failed */
    return (1);
  if (reduglbtab[1] != - reduglbtab[2]) {         /* If not all CRCs are equal */
    errorPrint ("archLoadMpiMulti: inconsistent architectures");
    return (1);
  }

  return (0);
}

/* This routine loads a target architecture
** on all the processes of the given communicator.
** Either one process holds a non-NULL stream,
** the contents of which are broadcast to the
** others, or all of them hold streams to the
** same architecture, which they all read.
** It returns:
** - 0   : on success.
** - !0  : on error.
*/

int
archLoadMpi (
Arch * restrict const       archptr,              /*+ Architecture to load               +*/
FILE * const                stream,               /*+ Stream of process, or NULL         +*/
MPI_Comm                    proccomm)             /*+ Communicator of loading processes  +*/
{
  int                 reduloctab[2];
  int                 reduglbtab[2];
  int                 procglbnbr;
  int                 proclocnum;

  if ((MPI_Comm_size (proccomm, &procglbnbr) != MPI_SUCCESS) ||
      (MPI_Comm_rank (proccomm, &proclocnum) != MPI_SUCCESS)) {
    errorPrint ("archLoadMpi: communication error (1)");
    return (1);
  }

  reduloctab[0] = (stream != NULL) ? 1 : 0;       /* Count number of streams     */
  reduloctab[1] = (stream != NULL) ? proclocnum : 0; /* Rank of root if only one */
  if (MPI_Allreduce (reduloctab, reduglbtab, 2, MPI_INT, MPI_SUM, proccomm) != MPI_SUCCESS) {
    errorPrint ("archLoadMpi: communication error (2)");
    return (1);
  }

  if (reduglbtab[0] == procglbnbr)                /* If all processes have a stream (including single process case) */
    return (archLoadMpiMulti (archptr, stream, proccomm));
  if (reduglbtab[0] == 1)                         /* If only one stream, broadcast it from its holder */
    return (archLoadMpiCent (archptr, stream, reduglbtab[1], proccomm));

  errorPrint ((reduglbtab[0] == 0)
              ? "archLoadMpi: no input stream provided"
              : "archLoadMpi: invalid number of input streams");
  return (1);
}
