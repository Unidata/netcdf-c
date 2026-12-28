/*! \file

Copyright 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2000, 2001, 2002,
2003, 2004, 2005, 2006, 2007, 2008, 2009, 2010, 2011, 2012, 2013, 2014,
2015, 2016, 2017, 2018
University Corporation for Atmospheric Research/Unidata.

See \ref copyright file for more info.

*/

#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <netcdf.h>
#include <netcdf_mem.h>

/* A CDF-5 header that stops part way through the numrecs field. nc_get_NC()
 * decoded numrecs without first checking that 8 bytes were left in the
 * header stream, so opening one of these read past the end of the memory
 * handed to nc_open_mem(). The memory is allocated at exactly the file size
 * so a sanitizer sees the real end of the object; nc_open_mem() keeps the
 * caller's buffer rather than copying it.
 */
static int
open_short_header(size_t len)
{
    unsigned char header[12];
    unsigned char *mem;
    int ncid, err, nerrs=0;

    memset(header, 0, sizeof(header));
    header[0] = 'C'; header[1] = 'D'; header[2] = 'F'; header[3] = 5;

    mem = (unsigned char *)malloc(len);
    if (mem == NULL) {
        printf("Error: cannot allocate %d bytes\n", (int)len);
        return 1;
    }
    memcpy(mem, header, len);

    err = nc_open_mem("tst_cdf5_short_header.nc", 0, len, mem, &ncid);
    if (err != NC_ENOTNC) {
        printf("Error: %d-byte CDF-5 header: nc_open_mem() expect NC_ENOTNC but got (%s)\n",
               (int)len, nc_strerror(err));
        nerrs++;
        if (err == NC_NOERR) nc_close(ncid);
    }
    free(mem);
    return nerrs;
}

int main(int argc, char *argv[])
{
    size_t len;
    int nerrs=0;

    /* 9 to 11 bytes: past the magic number, short of a full numrecs.
     * Anything smaller is rejected before the header walk begins. */
    for (len=9; len<=11; len++)
        nerrs += open_short_header(len);

    return (nerrs > 0);
}
