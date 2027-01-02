/*! \file

Copyright 2018, University Corporation for Atmospheric Research/Unidata.

See \ref copyright file for more info.

*/

/* The global attribute count in a CDF-5 header is a 64-bit value taken
 * straight from the file. v1h_get_NC_attrarray() used it to size the
 * NC_attr* array without checking the multiplication, so a count just
 * above SIZE_MAX/sizeof(NC_attr*) wrapped around and allocated room for
 * a single pointer while nelems kept the huge value. The attribute
 * lookups in libsrc/attr.m4 walk nelems entries, so nc_inq_attname() and
 * friends then read past the end of that array. This test builds such a
 * header and checks that nc_open() rejects it rather than reporting the
 * bogus count.
 */

#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <netcdf.h>

#define FILE_NAME "tst_cdf5_natts.nc"

/* The counts in a CDF-5 header are big endian, so emit the bytes
 * explicitly rather than copying host integers. */
static void
put_u32(FILE *f, unsigned int v)
{
    int i;
    for (i = 3; i >= 0; i--) fputc((int)((v >> (i * 8)) & 0xff), f);
}

static void
put_u64(FILE *f, unsigned long long v)
{
    int i;
    for (i = 7; i >= 0; i--) fputc((int)((v >> (i * 8)) & 0xff), f);
}

int main(int argc, char *argv[])
{
    FILE *f;
    int err, nerrs=0, ncid;

    /* One past the wrap point, so natts * sizeof(NC_attr*) truncates to
     * room for exactly one pointer. sizeof(void*) stands in for
     * sizeof(NC_attr*), which nc_test cannot see. */
    unsigned long long natts = (unsigned long long)(SIZE_MAX / sizeof(void *)) + 2;

    if ((f = fopen(FILE_NAME, "wb")) == NULL) {
        printf("Error: cannot create %s\n", FILE_NAME);
        return 1;
    }
    fwrite("CDF\5", 1, 4, f);  /* magic plus CDF-5 version */
    put_u64(f, 0);             /* numrecs */
    put_u32(f, 0);             /* dim_list: NC_UNSPECIFIED */
    put_u64(f, 0);
    put_u32(f, 12);            /* gatt_list: NC_ATTRIBUTE */
    put_u64(f, natts);
    put_u64(f, 1);             /* one attribute really follows: name "a" */
    fwrite("a\0\0\0", 1, 4, f);
    put_u32(f, 4);             /* NC_INT */
    put_u64(f, 1);             /* nelems */
    put_u32(f, 1);             /* value */
    put_u32(f, 0);             /* var_list: NC_UNSPECIFIED */
    put_u64(f, 0);
    fclose(f);

    err = nc_open(FILE_NAME, NC_NOWRITE, &ncid);
    /* NC_ENOTBUILT means CDF-5 support is not compiled in. */
    if (err != NC_ERANGE && err != NC_ENOTBUILT) {
        printf("Error: nc_open() expect NC_ERANGE but got (%s)\n",
               nc_strerror(err));
        nerrs++;
        if (err == NC_NOERR) nc_close(ncid);
    }

    remove(FILE_NAME);
    return (nerrs > 0);
}
