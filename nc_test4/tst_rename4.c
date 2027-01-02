/* This is part of the netCDF package.
   Copyright 2026 University Corporation for Atmospheric Research/Unidata
   See COPYRIGHT file for conditions of use.

   Test renames of dims and vars in netCDF-4/HDF5 files: the data, the
   dimids and the HDF5 dimension scales must stay right, also after
   nc_abort(). See https://github.com/Unidata/netcdf-c/issues/597.

   Each part shows one fault. To run one part only, give its number as
   the argument.
*/

#include <nc_tests.h>
#include "err_macros.h"
#include <hdf5.h>
#include <H5DSpublic.h>

#define FILE_NAME "tst_rename4.nc"
#define X_LEN 3
#define Y_LEN 2

/* The prefix of the HDF5 name of a var which shares its name with a
 * dim, but is not its coordinate var. */
#define SECRET_PREFIX "_nc4_non_coord_"

static const double x_data[X_LEN] = {1.5, 2.5, 3.5};
static const int y_data[Y_LEN] = {7, 8};

/* Check name, first dim and data of a double var of length X_LEN. */
static int
check_x_var(int ncid, int varid, const char *name, int dimid, const char *dim_name)
{
    char name_in[NC_MAX_NAME + 1];
    int ndims, dimid_in;
    size_t len;
    double data_in[X_LEN];

    if (nc_inq_var(ncid, varid, name_in, NULL, &ndims, &dimid_in, NULL)) ERR;
    if (strcmp(name_in, name) || ndims != 1 || dimid_in != dimid) ERR;
    if (nc_inq_dim(ncid, dimid, name_in, &len)) ERR;
    if (strcmp(name_in, dim_name) || len != X_LEN) ERR;
    if (nc_get_var_double(ncid, varid, data_in)) ERR;
    for (int i = 0; i < X_LEN; i++)
        if (data_in[i] != x_data[i]) ERR;
    return 0;
}

/* Check with HDF5 that the first axis of a dataset has one scale, that
 * it is the dataset with this path, and that both know each other. */
static int
check_scale(const char *dataset, const char *scale)
{
    hid_t fileid, datasetid, scaleid;

    if ((fileid = H5Fopen(FILE_NAME, H5F_ACC_RDONLY, H5P_DEFAULT)) < 0) ERR;
    if ((datasetid = H5Dopen2(fileid, dataset, H5P_DEFAULT)) < 0) ERR;
    if ((scaleid = H5Dopen2(fileid, scale, H5P_DEFAULT)) < 0) ERR;
    if (H5DSget_num_scales(datasetid, 0) != 1) ERR;
    if (H5DSis_attached(datasetid, scaleid, 0) <= 0) ERR;
    if (H5Dclose(scaleid) < 0) ERR;
    if (H5Dclose(datasetid) < 0) ERR;
    if (H5Fclose(fileid) < 0) ERR;
    return 0;
}

/* Create a file with the dims x and y, and a var v(x) with data. */
static int
create_file(int *ncidp, int *dimids, int *varidp)
{
    if (nc_create(FILE_NAME, NC_CLOBBER | NC_NETCDF4, ncidp)) ERR;
    if (nc_def_dim(*ncidp, "x", X_LEN, &dimids[0])) ERR;
    if (nc_def_dim(*ncidp, "y", Y_LEN, &dimids[1])) ERR;
    if (nc_def_var(*ncidp, "v", NC_DOUBLE, 1, &dimids[0], varidp)) ERR;
    if (nc_enddef(*ncidp)) ERR;
    if (nc_put_var_double(*ncidp, *varidp, x_data)) ERR;
    return 0;
}

/* A var which gets the name of its dim became the coordinate var, but
 * lost its data. Its dataset now comes after the one of the dim y, so
 * this also tests that the dimids stay the same. */
static int
var_becomes_coord(void)
{
    int ncid, dimids[2], varid;

    if (create_file(&ncid, dimids, &varid)) ERR;
    if (nc_redef(ncid)) ERR;
    if (nc_rename_var(ncid, varid, "x")) ERR;
    if (nc_enddef(ncid)) ERR;
    if (check_x_var(ncid, varid, "x", dimids[0], "x")) ERR;
    if (nc_close(ncid)) ERR;
    if (nc_open(FILE_NAME, NC_NOWRITE, &ncid)) ERR;
    if (check_x_var(ncid, varid, "x", dimids[0], "x")) ERR;
    if (nc_close(ncid)) ERR;
    return 0;
}

/* The same, but the dim gets the name of the var. */
static int
dim_makes_coord(void)
{
    int ncid, dimids[2], varid;

    if (create_file(&ncid, dimids, &varid)) ERR;
    if (nc_redef(ncid)) ERR;
    if (nc_rename_dim(ncid, dimids[0], "v")) ERR;
    if (nc_enddef(ncid)) ERR;
    if (check_x_var(ncid, varid, "v", dimids[0], "v")) ERR;
    if (nc_close(ncid)) ERR;
    if (nc_open(FILE_NAME, NC_NOWRITE, &ncid)) ERR;
    if (check_x_var(ncid, varid, "v", dimids[0], "v")) ERR;
    if (nc_close(ncid)) ERR;
    return 0;
}

/* After a file was opened again, a rename did not detach the old
 * dimension scale from the vars. */
static int
scales_after_open(void)
{
    int ncid, dimids[2], varid;

    if (create_file(&ncid, dimids, &varid)) ERR;
    if (nc_close(ncid)) ERR;
    if (nc_open(FILE_NAME, NC_WRITE, &ncid)) ERR;
    if (nc_rename_dim(ncid, dimids[0], "x2")) ERR;
    if (nc_close(ncid)) ERR;
    if (check_scale("/v", "/x2")) ERR;
    if (nc_open(FILE_NAME, NC_NOWRITE, &ncid)) ERR;
    if (check_x_var(ncid, varid, "v", dimids[0], "x2")) ERR;
    if (nc_close(ncid)) ERR;
    return 0;
}

/* Create a file with a var named x, which does not use the dim x. */
static int
create_secret_name_file(int *ncidp, int *varidp)
{
    int dimids[2], grpid;

    if (nc_create(FILE_NAME, NC_CLOBBER | NC_NETCDF4, ncidp)) ERR;
    if (nc_def_dim(*ncidp, "x", X_LEN, &dimids[0])) ERR;
    if (nc_def_dim(*ncidp, "y", Y_LEN, &dimids[1])) ERR;
    if (nc_def_var(*ncidp, "x", NC_INT, 1, &dimids[1], varidp)) ERR;
    if (nc_def_grp(*ncidp, "g", &grpid)) ERR;
    if (nc_enddef(*ncidp)) ERR;
    if (nc_put_var_int(*ncidp, *varidp, y_data)) ERR;
    return 0;
}

/* Check that the var is named z, and that the dims kept their names. */
static int
check_secret_name_file(int varid)
{
    int ncid, dimid_in, data_in[Y_LEN];
    char name_in[NC_MAX_NAME + 1];

    if (nc_open(FILE_NAME, NC_NOWRITE, &ncid)) ERR;
    if (nc_inq_dimname(ncid, 0, name_in)) ERR;
    if (strcmp(name_in, "x")) ERR;
    if (nc_inq_dimname(ncid, 1, name_in)) ERR;
    if (strcmp(name_in, "y")) ERR;
    if (nc_inq_var(ncid, varid, name_in, NULL, NULL, &dimid_in, NULL)) ERR;
    if (strcmp(name_in, "z") || dimid_in != 1) ERR;
    if (nc_get_var_int(ncid, varid, data_in)) ERR;
    for (int i = 0; i < Y_LEN; i++)
        if (data_in[i] != y_data[i]) ERR;
    if (nc_close(ncid)) ERR;
    return 0;
}

/* The rename of a var with a secret HDF5 name renamed the dim of the
 * same name instead. */
static int
var_with_secret_name(void)
{
    int ncid, varid;

    if (create_secret_name_file(&ncid, &varid)) ERR;
    if (nc_close(ncid)) ERR;
    if (nc_open(FILE_NAME, NC_WRITE, &ncid)) ERR;
    if (nc_rename_var(ncid, varid, "z")) ERR;
    if (nc_close(ncid)) ERR;
    return check_secret_name_file(varid);
}

/* The same after a rename which failed: the name g belongs to a group. */
static int
after_failed_rename(void)
{
    int ncid, varid;
    char name_in[NC_MAX_NAME + 1];

    if (create_secret_name_file(&ncid, &varid)) ERR;
    if (!nc_rename_var(ncid, varid, "g")) ERR;
    if (nc_inq_varname(ncid, varid, name_in)) ERR;
    if (strcmp(name_in, "x")) ERR;
    if (nc_rename_var(ncid, varid, "z")) ERR;
    if (nc_close(ncid)) ERR;
    return check_secret_name_file(varid);
}

/* nc_rename_dim() with the ncid of a child group looked in that group
 * for the new name, which is taken in the group of the dim. */
static int
dim_of_parent_group(void)
{
    int ncid, grpid, dimids[2], varid, dimid_in;

    if (create_file(&ncid, dimids, &varid)) ERR;
    if (nc_def_grp(ncid, "g", &grpid)) ERR;
    if (nc_rename_dim(grpid, dimids[0], "y") != NC_ENAMEINUSE) ERR;
    if (nc_rename_dim(grpid, dimids[0], "v")) ERR;
    if (nc_inq_dimid(ncid, "v", &dimid_in)) ERR;
    if (dimid_in != dimids[0]) ERR;
    if (nc_close(ncid)) ERR;
    if (nc_open(FILE_NAME, NC_NOWRITE, &ncid)) ERR;
    if (check_x_var(ncid, varid, "v", dimids[0], "v")) ERR;
    if (nc_close(ncid)) ERR;
    return 0;
}

/* A rename crashed if a var without dims got the name of a dim. */
static int
scalar_var(void)
{
    int ncid, dimids[2], varid, scalar_varid, ndims, data_in;
    char name_in[NC_MAX_NAME + 1];

    if (create_file(&ncid, dimids, &varid)) ERR;
    if (nc_redef(ncid)) ERR;
    if (nc_def_var(ncid, "s", NC_INT, 0, NULL, &scalar_varid)) ERR;
    if (nc_enddef(ncid)) ERR;
    if (nc_put_var_int(ncid, scalar_varid, y_data)) ERR;
    if (nc_rename_var(ncid, scalar_varid, "y")) ERR;
    if (nc_close(ncid)) ERR;
    if (nc_open(FILE_NAME, NC_NOWRITE, &ncid)) ERR;
    if (nc_inq_var(ncid, scalar_varid, name_in, NULL, &ndims, NULL, NULL)) ERR;
    if (strcmp(name_in, "y") || ndims) ERR;
    if (nc_get_var_int(ncid, scalar_varid, &data_in)) ERR;
    if (data_in != y_data[0]) ERR;
    if (check_x_var(ncid, varid, "v", dimids[0], "x")) ERR;
    if (nc_close(ncid)) ERR;
    return 0;
}

/* nc_abort() after a rename lost the dim. It must keep the rename and
 * drop what was defined since nc_redef(). */
static int
abort_after_rename(void)
{
    int ncid, dimids[2], varid, id, natts, nvars, ndims;

    if (create_file(&ncid, dimids, &varid)) ERR;
    if (nc_close(ncid)) ERR;
    if (nc_open(FILE_NAME, NC_WRITE, &ncid)) ERR;
    if (nc_redef(ncid)) ERR;
    if (nc_rename_dim(ncid, dimids[0], "x2")) ERR;
    if (nc_def_dim(ncid, "new_dim", 4, &id)) ERR;
    if (nc_def_var(ncid, "new_var", NC_INT, 1, &id, &id)) ERR;
    if (nc_def_var(ncid, "y", NC_INT, 1, &dimids[1], &id)) ERR;
    if (nc_put_att_int(ncid, varid, "new_att", NC_INT, 1, y_data)) ERR;
    if (nc_abort(ncid)) ERR;
    if (check_scale("/v", "/x2")) ERR;
    if (nc_open(FILE_NAME, NC_NOWRITE, &ncid)) ERR;
    if (nc_inq(ncid, &ndims, &nvars, NULL, NULL)) ERR;
    if (ndims != 2 || nvars != 1) ERR;
    if (nc_inq_varnatts(ncid, varid, &natts)) ERR;
    if (natts) ERR;
    if (nc_inq_dimid(ncid, "y", &id)) ERR;
    if (id != dimids[1]) ERR;
    if (check_x_var(ncid, varid, "v", dimids[0], "x2")) ERR;
    if (nc_close(ncid)) ERR;
    return 0;
}

/* Without a rename, nc_abort() lost a dim if its coordinate var was
 * defined since nc_redef(). */
static int
abort_after_coord_var(void)
{
    int ncid, dimids[2], varid, id, nvars;

    if (create_file(&ncid, dimids, &varid)) ERR;
    if (nc_close(ncid)) ERR;
    if (nc_open(FILE_NAME, NC_WRITE, &ncid)) ERR;
    if (nc_redef(ncid)) ERR;
    if (nc_def_var(ncid, "x", NC_DOUBLE, 1, &dimids[0], &id)) ERR;
    if (nc_abort(ncid)) ERR;
    if (check_scale("/v", "/x")) ERR;
    if (nc_open(FILE_NAME, NC_NOWRITE, &ncid)) ERR;
    if (nc_inq_nvars(ncid, &nvars)) ERR;
    if (nvars != 1) ERR;
    if (check_x_var(ncid, varid, "v", dimids[0], "x")) ERR;
    if (nc_close(ncid)) ERR;
    return 0;
}

/* The prefix of the HDF5 name must fit. If it does not, the rename must
 * fail and change nothing. A rename of the dim did not check this. */
static int
long_names(void)
{
    int ncid, dimids[2], varid, other_varid;
    char name[NC_MAX_NAME + 1], name_in[NC_MAX_NAME + 1];
    size_t max_len = NC_MAX_NAME - strlen(SECRET_PREFIX);

    memset(name, 'n', sizeof(name));
    name[max_len + 1] = 0;
    if (create_file(&ncid, dimids, &varid)) ERR;
    if (nc_redef(ncid)) ERR;
    if (nc_def_var(ncid, name, NC_INT, 1, &dimids[1], &other_varid)) ERR;
    if (nc_enddef(ncid)) ERR;
    if (nc_rename_dim(ncid, dimids[0], name) != NC_EMAXNAME) ERR;
    if (check_x_var(ncid, varid, "v", dimids[0], "x")) ERR;

    /* One less fits. */
    name[max_len] = 0;
    if (nc_rename_var(ncid, other_varid, name)) ERR;
    if (nc_rename_dim(ncid, dimids[0], name)) ERR;
    if (nc_close(ncid)) ERR;
    if (nc_open(FILE_NAME, NC_NOWRITE, &ncid)) ERR;
    if (check_x_var(ncid, varid, "v", dimids[0], name)) ERR;
    if (nc_inq_varname(ncid, other_varid, name_in)) ERR;
    if (strcmp(name_in, name)) ERR;
    if (nc_close(ncid)) ERR;
    return 0;
}

/* nc_rename_var() did not normalize the name, so that nc_inq_varid()
 * did not find the var. */
static int
normalized_name(void)
{
    const char *decomposed = "A\xCC\x80"; /* A, combining grave accent */
    const char *composed = "\xC3\x80";    /* A with grave accent */
    int ncid, dimids[2], varid, varid_in;
    char name_in[NC_MAX_NAME + 1];

    if (create_file(&ncid, dimids, &varid)) ERR;
    if (nc_rename_var(ncid, varid, decomposed)) ERR;
    if (nc_inq_varid(ncid, decomposed, &varid_in)) ERR;
    if (varid_in != varid) ERR;
    if (nc_inq_varname(ncid, varid, name_in)) ERR;
    if (strcmp(name_in, composed)) ERR;
    if (nc_close(ncid)) ERR;
    if (nc_open(FILE_NAME, NC_NOWRITE, &ncid)) ERR;
    if (nc_inq_varid(ncid, decomposed, &varid_in)) ERR;
    if (varid_in != varid) ERR;
    if (nc_close(ncid)) ERR;
    return 0;
}

static const struct
{
    const char *title;
    int (*test)(void);
} parts[] = {
    {"var gets the name of its dim and keeps its data", var_becomes_coord},
    {"dim gets the name of its var, which keeps its data", dim_makes_coord},
    {"dimension scales after open and rename", scales_after_open},
    {"rename of a var with a secret HDF5 name", var_with_secret_name},
    {"rename of such a var after a failed rename", after_failed_rename},
    {"rename of a dim with the ncid of a child group", dim_of_parent_group},
    {"var without dims gets the name of a dim", scalar_var},
    {"nc_abort() after a rename", abort_after_rename},
    {"nc_abort() after the definition of a coordinate var", abort_after_coord_var},
    {"names too long for the prefix", long_names},
    {"name is normalized", normalized_name},
};

int
main(int argc, char **argv)
{
    int num_parts = (int)(sizeof(parts) / sizeof(parts[0]));
    int only = argc > 1 ? atoi(argv[1]) : 0;

    printf("\n*** Testing renames of dims and vars.\n");
    for (int i = 0; i < num_parts; i++)
    {
        if (only && only != i + 1)
            continue;
        printf("*** testing part %d: %s...", i + 1, parts[i].title);
        fflush(stdout);
        if (parts[i].test()) ERR;
        SUMMARIZE_ERR;
    }
    FINAL_RESULTS;
}
