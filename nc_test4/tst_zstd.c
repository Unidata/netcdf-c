/* This is part of the netCDF package.
   Copyright 2018 University Corporation for Atmospheric Research/Unidata
   See COPYRIGHT file for conditions of use.

   Test netcdf-4 variables.
   Ed Hartnett, 8/7/24
*/

#include "nc_tests.h"
#include "err_macros.h"
#include "netcdf.h"
#include "netcdf_filter.h"
#include <sys/stat.h>

#define FILE_NAME "tst_zstd.nc"
#define VAR_FLOAT_NAME "GALE_data"
#define VAR_DOUBLE_NAME "ERICA_data"
#define VAR_INT_NAME "BOB_data"
#define NDIM2 2
#define DIM1_NAME "x"
#define DIM1_LEN 2
#define DIM2_NAME "y"
#define DIM2_LEN 3

int
main(int argc, char **argv)
{
   int ncid, dimids[NDIM2];
   int float_varid, double_varid;
   float float_in[DIM1_LEN][DIM2_LEN], float_out[DIM1_LEN][DIM2_LEN] = {{-.1f, 9999.99f, 100.001f},{-.1f, 9999.99f, 100.001f}};
   double double_in[DIM1_LEN][DIM2_LEN], double_out[DIM1_LEN][DIM2_LEN] = {{0.02, .1128, 1090.1},{0.02, .1128, 1090.1}};
   int i, j, ret;


   printf("\n*** Testing netcdf-4 zstd compression.\n");

   printf("*** testing netcdf-4 zstd with float...");
   {
      int nvars_in, varids_in[2];

      /* Create a netcdf file with one dim and two vars. */
      if (nc_create(FILE_NAME, NC_NETCDF4, &ncid)) ERR;
      if (nc_def_dim(ncid, DIM1_NAME, DIM1_LEN, &dimids[0])) ERR;
      if (nc_def_dim(ncid, DIM2_NAME, DIM2_LEN, &dimids[1])) ERR;
      if (nc_def_var(ncid, VAR_FLOAT_NAME, NC_FLOAT, 2, dimids, &float_varid)) ERR;
      if (nc_def_var(ncid, VAR_DOUBLE_NAME, NC_DOUBLE, 2, dimids, &double_varid)) ERR;
      if ((ret = nc_def_var_zstandard(ncid, float_varid, 4)))
      {
	  printf("error: %s\n", nc_strerror(ret));
	  ERR;
      }
      if (nc_def_var_zstandard(ncid, double_varid, 4)) ERR;
      if (nc_put_var_float(ncid, float_varid, (float *)float_out)) ERR;
      if (nc_put_var_double(ncid, double_varid, (double *)double_out)) ERR;
      if (nc_close(ncid)) ERR;

      /* Open the file and make sure nc_inq_varids yields correct
       * result. */
      if (nc_open(FILE_NAME, NC_NOWRITE, &ncid)) ERR;
      if (nc_inq_varids(ncid, &nvars_in, varids_in)) ERR;
      if (nvars_in != 2 || varids_in[0] != 0 || varids_in[1] != 1) ERR;
      if (nc_get_var_float(ncid, float_varid, (float *)float_in)) ERR;
      if (nc_get_var_double(ncid, double_varid, (double *)double_in)) ERR;
      for (i = 0; i < DIM1_LEN; i++)
      {
          for (j = 0; j < DIM2_LEN; j++)
          {
              if (float_in[i][j] != float_out[i][j]) ERR;
              if (double_in[i][j] != double_out[i][j]) ERR;
          }
      }
          
      
      if (nc_close(ncid)) ERR;
   }

   SUMMARIZE_ERR;
   printf("*** testing netcdf-4 zstd with no level parameter...");
#define NOLEVEL_LEN 100000
   {
      static int int_out[NOLEVEL_LEN], int_in[NOLEVEL_LEN];
      int dimid, varid, hasfilter, level;
      size_t nparams;
      struct stat st;

      for (i = 0; i < NOLEVEL_LEN; i++)
         int_out[i] = i % 10;

      /* Define zstd with no cd_values, so the filter uses its default level. */
      if (nc_create(FILE_NAME, NC_NETCDF4|NC_CLOBBER, &ncid)) ERR;
      if (nc_def_dim(ncid, DIM1_NAME, NOLEVEL_LEN, &dimid)) ERR;
      if (nc_def_var(ncid, VAR_INT_NAME, NC_INT, 1, &dimid, &varid)) ERR;
      if (nc_def_var_filter(ncid, varid, H5Z_FILTER_ZSTD, 0, NULL)) ERR;
      if (nc_put_var_int(ncid, varid, int_out)) ERR;
      if (nc_close(ncid)) ERR;

      /* The filter is optional in HDF5, so a failing filter would leave the
       * data uncompressed instead of returning an error. */
      if (stat(FILE_NAME, &st)) ERR;
      if (st.st_size >= (off_t)sizeof(int_out) / 4) ERR;

      if (nc_open(FILE_NAME, NC_NOWRITE, &ncid)) ERR;
      if (nc_inq_var_filter_info(ncid, varid, H5Z_FILTER_ZSTD, &nparams, NULL)) ERR;
      if (nparams != 0) ERR;
      if (nc_inq_var_zstandard(ncid, varid, &hasfilter, &level)) ERR;
      if (!hasfilter || level != 3) ERR;
      if (nc_get_var_int(ncid, varid, int_in)) ERR;
      for (i = 0; i < NOLEVEL_LEN; i++)
         if (int_in[i] != int_out[i]) ERR;
      if (nc_close(ncid)) ERR;
   }

   SUMMARIZE_ERR;
   FINAL_RESULTS;
}
