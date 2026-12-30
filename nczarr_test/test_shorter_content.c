/* This is part of the netCDF package.
   Copyright 2026 University Corporation for Atmospheric Research/Unidata
   See COPYRIGHT file for conditions of use.

   Test that a dataset can still be read after its metadata has become
   shorter: nothing of the older, longer content may stay in the store.
*/

#include <config.h>
#include <nc_tests.h>
#include "err_macros.h"
#include "netcdf.h"

#define DIMLEN 3
#define LONGTEXT "a text that is a good deal longer than the other one"
#define SHORTTEXT "short"

static int
puttext(int ncid, int varid, const char* text)
{
    return nc_put_att_text(ncid, varid, "text", strlen(text), text);
}

static int
checktext(int ncid, int varid)
{
    char text[NC_MAX_NAME + 1];
    size_t len;

    if (nc_inq_attlen(ncid, varid, "text", &len)) return 1;
    if (len != strlen(SHORTTEXT)) return 1;
    if (nc_get_att_text(ncid, varid, "text", text)) return 1;
    return strncmp(text, SHORTTEXT, len) != 0;
}

static int
testshorter(const char* url)
{
    int ncid, dimid, varid, i;
    int data[DIMLEN] = {1, 2, 3}, back[DIMLEN];

    printf("\n*** Testing shorter metadata: %s...", url);

    if (nc_create(url, NC_NETCDF4|NC_CLOBBER, &ncid)) ERR;
    if (nc_def_dim(ncid, "x", DIMLEN, &dimid)) ERR;
    if (nc_def_var(ncid, "v", NC_INT, 1, &dimid, &varid)) ERR;
    if (puttext(ncid, NC_GLOBAL, LONGTEXT)) ERR;
    if (puttext(ncid, varid, LONGTEXT)) ERR;
    if (nc_put_att_text(ncid, varid, "gone", strlen(LONGTEXT), LONGTEXT)) ERR;
    if (nc_put_var_int(ncid, varid, data)) ERR;
    if (nc_close(ncid)) ERR;

    if (nc_open(url, NC_WRITE, &ncid)) ERR;
    if (nc_inq_varid(ncid, "v", &varid)) ERR;
    if (puttext(ncid, NC_GLOBAL, SHORTTEXT)) ERR;
    if (puttext(ncid, varid, SHORTTEXT)) ERR;
    if (nc_del_att(ncid, varid, "gone")) ERR;
    if (nc_close(ncid)) ERR;

    if (nc_open(url, NC_NOWRITE, &ncid)) ERR;
    if (nc_inq_varid(ncid, "v", &varid)) ERR;
    if (checktext(ncid, NC_GLOBAL)) ERR;
    if (checktext(ncid, varid)) ERR;
    if (nc_inq_attid(ncid, varid, "gone", NULL) != NC_ENOTATT) ERR;
    if (nc_get_var_int(ncid, varid, back)) ERR;
    for (i = 0; i < DIMLEN; i++)
        if (back[i] != data[i]) ERR;
    if (nc_close(ncid)) ERR;

    SUMMARIZE_ERR;
    return 0;
}

int
main(void)
{
    testshorter("file://tmp_shorter_content.zarr#mode=nczarr,file");
    testshorter("file://tmp_shorter_content_pure.zarr#mode=zarr,file");
#ifdef NETCDF_ENABLE_NCZARR_ZIP
    testshorter("file://tmp_shorter_content.zip#mode=nczarr,zip");
#endif
    FINAL_RESULTS;
}
