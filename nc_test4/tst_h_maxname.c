/* This is part of the netCDF package.  Copyright 2018 University
   Corporation for Atmospheric Research/Unidata See COPYRIGHT file for
   conditions of use.

   HDF5 puts no limit on the length of an object or attribute name, but
   the netCDF model limits names to NC_MAX_NAME characters, which is all
   the room the nc_inq_* functions have in the caller's buffer. This
   program builds plain HDF5 files with over-long names and checks that
   they are reported as errors instead of overrunning that buffer.

   See https://github.com/Unidata/netcdf-c/issues/3463
*/

#include <config.h>
#include <nc_tests.h>
#include <err_macros.h>
#include <hdf5.h>
#include <stddef.h>

#define FILE_ATT "tst_h_maxname_att.h5"
#define FILE_OBJ "tst_h_maxname_obj.h5"
#define FILE_OK  "tst_h_maxname_ok.h5"
#define VAR_NAME "v"
#define ATT_NAME "a"
#define LONG_LEN (NC_MAX_NAME + 64)

/* Write a plain HDF5 file holding one scalar int dataset called
 * dsetname, carrying one scalar int attribute called attname. */
static int
build_file(const char *path, const char *dsetname, const char *attname)
{
    hid_t fileid, spaceid, dsetid, attid;
    int value = 42;

    if ((fileid = H5Fcreate(path, H5F_ACC_TRUNC, H5P_DEFAULT,
                            H5P_DEFAULT)) < 0) ERR;
    if ((spaceid = H5Screate(H5S_SCALAR)) < 0) ERR;
    if ((dsetid = H5Dcreate2(fileid, dsetname, H5T_NATIVE_INT, spaceid,
                             H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)) < 0) ERR;
    if (H5Dwrite(dsetid, H5T_NATIVE_INT, H5S_ALL, H5S_ALL, H5P_DEFAULT,
                 &value) < 0) ERR;
    if ((attid = H5Acreate2(dsetid, attname, H5T_NATIVE_INT, spaceid,
                            H5P_DEFAULT, H5P_DEFAULT)) < 0) ERR;
    if (H5Awrite(attid, H5T_NATIVE_INT, &value) < 0) ERR;
    if (H5Aclose(attid) < 0) ERR;
    if (H5Dclose(dsetid) < 0) ERR;
    if (H5Sclose(spaceid) < 0) ERR;
    if (H5Fclose(fileid) < 0) ERR;
    return 0;
}

int
main()
{
    char longname[LONG_LEN + 1];
    char maxname[NC_MAX_NAME + 1];
    char name[NC_MAX_NAME + 1];
    int ncid, varid;

    memset(longname, 'a', LONG_LEN);
    longname[LONG_LEN] = '\0';
    memset(maxname, 'b', NC_MAX_NAME);
    maxname[NC_MAX_NAME] = '\0';

    printf("\n*** Testing HDF5 names longer than NC_MAX_NAME.\n");

    printf("*** Checking an attribute name longer than NC_MAX_NAME...");
    {
        if (build_file(FILE_ATT, VAR_NAME, longname)) ERR;
        if (nc_open(FILE_ATT, NC_NOWRITE, &ncid)) ERR;
        if (nc_inq_varid(ncid, VAR_NAME, &varid)) ERR;
        if (nc_inq_attname(ncid, varid, 0, name) != NC_EMAXNAME) ERR;
        if (nc_close(ncid)) ERR;
    }
    SUMMARIZE_ERR;

    printf("*** Checking a variable name longer than NC_MAX_NAME...");
    {
        if (build_file(FILE_OBJ, longname, ATT_NAME)) ERR;
        if (!nc_open(FILE_OBJ, NC_NOWRITE, &ncid))
        {
            nc_close(ncid);
            ERR;
        }
    }
    SUMMARIZE_ERR;

    printf("*** Checking names of exactly NC_MAX_NAME characters still work...");
    {
        if (build_file(FILE_OK, maxname, maxname)) ERR;
        if (nc_open(FILE_OK, NC_NOWRITE, &ncid)) ERR;
        if (nc_inq_varid(ncid, maxname, &varid)) ERR;
        if (nc_inq_varname(ncid, varid, name)) ERR;
        if (strcmp(name, maxname)) ERR;
        if (nc_inq_attname(ncid, varid, 0, name)) ERR;
        if (strcmp(name, maxname)) ERR;
        if (nc_close(ncid)) ERR;
    }
    SUMMARIZE_ERR;

    FINAL_RESULTS;
}
