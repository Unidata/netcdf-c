/* This is part of the netCDF package.
   Copyright 2026 University Corporation for Atmospheric Research/Unidata
   See COPYRIGHT file for conditions of use.

   Regression test for a heap buffer overflow in read_coord_dimids().

   The hidden _Netcdf4Coordinates attribute of a multi-dimensional
   coordinate variable holds one integer dimid per dimension.  The
   reader checked only the number of points, not the element type, and
   read the attribute straight into var->dimids, a buffer sized for
   var->ndims ints.  A file whose attribute has the right number of
   points but a wider element type overran that buffer during nc_open.

   Build the file with raw HDF5 so the attribute element type is not an
   int, then confirm nc_open rejects it instead of crashing. */

#include <nc_tests.h>
#include "err_macros.h"
#include <hdf5.h>

#define FILE_NAME "tst_coord_overflow.h5"
#define VAR_NAME "v"
#define NDIMS 2

/* Write a dataset carrying a _Netcdf4Coordinates attribute with NDIMS
   points but ELEM_SIZE-byte string elements. */
static int
build_file(const char *path, size_t elem_size)
{
    hid_t file, space, dset, attr, atype, aspace;
    hsize_t dims[NDIMS] = {2, 3};
    hsize_t apoints = NDIMS;
    char *payload;

    if ((file = H5Fcreate(path, H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT)) < 0) ERR;
    if ((space = H5Screate_simple(NDIMS, dims, NULL)) < 0) ERR;
    if ((dset = H5Dcreate2(file, VAR_NAME, H5T_NATIVE_INT, space,
                           H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)) < 0) ERR;

    if ((atype = H5Tcopy(H5T_C_S1)) < 0) ERR;
    if (H5Tset_size(atype, elem_size) < 0) ERR;
    if ((aspace = H5Screate_simple(1, &apoints, NULL)) < 0) ERR;
    if ((attr = H5Acreate2(dset, "_Netcdf4Coordinates", atype, aspace,
                           H5P_DEFAULT, H5P_DEFAULT)) < 0) ERR;
    if (!(payload = calloc(NDIMS, elem_size))) ERR;
    memset(payload, 'A', NDIMS * elem_size);
    if (H5Awrite(attr, atype, payload) < 0) ERR;
    free(payload);

    if (H5Aclose(attr) < 0) ERR;
    if (H5Sclose(aspace) < 0) ERR;
    if (H5Tclose(atype) < 0) ERR;
    if (H5Dclose(dset) < 0) ERR;
    if (H5Sclose(space) < 0) ERR;
    if (H5Fclose(file) < 0) ERR;
    return 0;
}

int
main(void)
{
    printf("\n*** Testing read_coord_dimids() against a malformed coordinates attribute.\n");
    printf("*** testing that a wide-element _Netcdf4Coordinates attribute is rejected...");
    {
        size_t sizes[] = {8, 64, 512, 4096};
        size_t i;

        for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++)
        {
            int ncid, status;

            if (build_file(FILE_NAME, sizes[i])) ERR;

            /* nc_open must not crash; it must report a metadata error. */
            status = nc_open(FILE_NAME, NC_NOWRITE, &ncid);
            if (status == NC_NOERR)
            {
                if (nc_close(ncid)) ERR;
                fprintf(stderr, "\nelement size %zu was accepted\n", sizes[i]);
                ERR;
            }
        }
    }
    SUMMARIZE_ERR;
    FINAL_RESULTS;
}
