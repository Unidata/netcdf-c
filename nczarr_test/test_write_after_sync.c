/* This is part of the netCDF package.
   Copyright 2026 University Corporation for Atmospheric Research/Unidata
   See COPYRIGHT file for conditions of use.

   Test that data can be read and written after nc_sync() or after a change of
   the metadata, both of which write the chunks that are in the cache, and that
   a chunk can be written again when it compresses better than before.
*/

#include <config.h>
#include <nc_tests.h>
#include "err_macros.h"
#include "netcdf.h"
#include "netcdf_filter.h"

#define NSTEPS 4
#define DIMLEN 50
#define NVARS 4 /* plain, deflate, zstd and text */

static float data[NSTEPS][DIMLEN];
static const float zeros[NSTEPS][DIMLEN];
static const char* text[NSTEPS] = {"one", "a longer text", "three", "4"};

/* Compare the first nsteps steps of all variables */
static int
check(int ncid, const int* varids, size_t nsteps, const void* expected)
{
    size_t start[2] = {0, 0}, count[2] = {nsteps, DIMLEN}, i;
    float back[NSTEPS][DIMLEN];
    char* textback[NSTEPS];
    int v, errors = 0;

    for (v = 0; v < NVARS - 1; v++) {
        if (nc_get_vara_float(ncid, varids[v], start, count, &back[0][0])) return 1;
        if (memcmp(back, expected, nsteps * sizeof(data[0]))) errors++;
    }
    if (nc_get_vara_string(ncid, varids[NVARS - 1], start, count, textback)) return 1;
    for (i = 0; i < nsteps; i++)
        if (textback[i] == NULL || strcmp(textback[i], text[i])) errors++;
    if (nc_free_string(nsteps, textback)) return 1;
    return errors;
}

static int
testsync(const char* url)
{
    int ncid, dimids[2], varids[NVARS], v;
    size_t chunks[2] = {NSTEPS, DIMLEN}, start[2] = {0, 0}, count[2] = {1, DIMLEN}, i;

    printf("\n*** Testing reading and writing after nc_sync: %s...", url);

    if (nc_create(url, NC_NETCDF4|NC_CLOBBER, &ncid)) ERR;
    if (nc_def_dim(ncid, "time", NSTEPS, &dimids[0])) ERR;
    if (nc_def_dim(ncid, "x", DIMLEN, &dimids[1])) ERR;
    if (nc_def_var(ncid, "plain", NC_FLOAT, 2, dimids, &varids[0])) ERR;
    if (nc_def_var(ncid, "deflate", NC_FLOAT, 2, dimids, &varids[1])) ERR;
    if (nc_def_var(ncid, "zstd", NC_FLOAT, 2, dimids, &varids[2])) ERR;
    if (nc_def_var(ncid, "text", NC_STRING, 1, dimids, &varids[3])) ERR;
    for (v = 0; v < NVARS; v++)
        if (nc_def_var_chunking(ncid, varids[v], NC_CHUNKED, chunks)) ERR;
    if (nc_inq_filter_avail(ncid, H5Z_FILTER_DEFLATE) == NC_NOERR) {
        if (nc_def_var_deflate(ncid, varids[1], 0, 1, 1)) ERR;
    } else
        printf("no deflate plugin...");
    if (nc_inq_filter_avail(ncid, H5Z_FILTER_ZSTD) == NC_NOERR) {
        if (nc_def_var_zstandard(ncid, varids[2], 1)) ERR;
    } else
        printf("no zstd plugin...");
    if (nc_enddef(ncid)) ERR;

    /* All the steps are in the same chunk */
    for (i = 0; i < NSTEPS; i++) {
        start[0] = i;
        for (v = 0; v < NVARS - 1; v++)
            if (nc_put_vara_float(ncid, varids[v], start, count, data[i])) ERR;
        if (nc_put_vara_string(ncid, varids[NVARS - 1], start, count, &text[i])) ERR;
        if (i % 2) {
            if (nc_sync(ncid)) ERR;
        } else {
            if (nc_redef(ncid)) ERR;
            if (nc_put_att_text(ncid, NC_GLOBAL, "state", 7, "written")) ERR;
            if (nc_enddef(ncid)) ERR;
        }
        if (check(ncid, varids, i + 1, data)) ERR;
    }
    if (nc_close(ncid)) ERR;

    if (nc_open(url, NC_WRITE, &ncid)) ERR;
    if (check(ncid, varids, NSTEPS, data)) ERR;
    /* Write chunks that need less space than those that are there */
    for (v = 0; v < NVARS - 1; v++)
        if (nc_put_var_float(ncid, varids[v], &zeros[0][0])) ERR;
    if (nc_close(ncid)) ERR;

    if (nc_open(url, NC_NOWRITE, &ncid)) ERR;
    if (check(ncid, varids, NSTEPS, zeros)) ERR;
    if (nc_close(ncid)) ERR;

    SUMMARIZE_ERR;
    return 0;
}

int
main(void)
{
    int i, j;

    for (i = 0; i < NSTEPS; i++)
        for (j = 0; j < DIMLEN; j++)
            data[i][j] = (float)(273.15 + i + 0.01 * j);

    testsync("file://tmp_write_after_sync.zarr#mode=nczarr,file");
#ifdef NETCDF_ENABLE_NCZARR_ZIP
    testsync("file://tmp_write_after_sync.zip#mode=nczarr,zip");
#endif
    FINAL_RESULTS;
}
