/*! \file

Copyright 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2000, 2001, 2002,
2003, 2004, 2005, 2006, 2007, 2008, 2009, 2010, 2011, 2012, 2013, 2014,
2015, 2016, 2017, 2018
University Corporation for Atmospheric Research/Unidata.

See \ref copyright file for more info.

*/

#include <config.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <netcdf.h>

/* The three header array parsers in libsrc/v1hpg.c read their element
 * count straight from the file. The dim and var array parsers refuse
 * counts whose element-count * pointer-size product would wrap size_t
 * (see v1h_get_NC_dimarray and v1h_get_NC_vararray); the attribute
 * array parser must apply the same check. In CDF-5 files the count is
 * a 64-bit field, so a header claiming 2^61 global attributes makes
 * the product wrap to zero bytes. Before the fix such a file opened
 * successfully with a zero-byte attribute allocation; with the fix it
 * is rejected with NC_ERANGE, like the sibling parsers.
 *
 * These files are intentionally hand-built byte streams, not created
 * through the API: the counts they carry cannot be expressed through
 * nc_def_var/nc_put_att.
 */

#define FILE_ATTACK_GATT "tst_cdf5_attr_nelems_gatt.nc"
#define FILE_ATTACK_DIM "tst_cdf5_attr_nelems_dim.nc"
#define FILE_ATTACK_VAR "tst_cdf5_attr_nelems_var.nc"
#define FILE_CONTROL "tst_cdf5_attr_nelems_ok.nc"

#define NCTYPE_DIMENSION 0x0000000A
#define NCTYPE_VARIABLE 0x0000000B
#define NCTYPE_ATTRIBUTE 0x0000000C

#define COUNT_WRAPS (0x2000000000000000ULL) /* * sizeof(ptr) wraps to 0 */

static void
put32(unsigned char *p, unsigned long v) {
	p[0] = (unsigned char)(v >> 24);
	p[1] = (unsigned char)(v >> 16);
	p[2] = (unsigned char)(v >> 8);
	p[3] = (unsigned char)v;
}

static void
put64(unsigned char *p, unsigned long long v) {
	int i;
	for (i = 0; i < 8; i++) p[i] = (unsigned char)(v >> (56 - 8 * i));
}

/* CDF-5 header: magic, numrecs, then the dim/gatt/var lists, each as
 * tag + count (tag 0 + count 0 is the ABSENT form). */
static size_t
build_file(unsigned char *f, unsigned long dim_tag, unsigned long long dim_nelems,
           unsigned long gatt_tag, unsigned long long gatt_nelems,
           unsigned long var_tag, unsigned long long var_nelems) {
	size_t o = 0;
	memcpy(f + o, "CDF\x05", 4); o += 4;
	put64(f + o, 0); o += 8;            /* numrecs */
	put32(f + o, dim_tag); o += 4;      /* dim_list */
	put64(f + o, dim_nelems); o += 8;
	put32(f + o, gatt_tag); o += 4;     /* gatt_list */
	put64(f + o, gatt_nelems); o += 8;
	put32(f + o, var_tag); o += 4;      /* var_list */
	put64(f + o, var_nelems); o += 8;
	return o;
}

/* Valid CDF-5 file carrying one one-character NC_CHAR global attribute. */
static size_t
build_control(unsigned char *f) {
	size_t o = 0;
	memcpy(f + o, "CDF\x05", 4); o += 4;
	put64(f + o, 0); o += 8;                 /* numrecs */
	put32(f + o, 0); o += 4;                 /* dim_list ABSENT */
	put64(f + o, 0); o += 8;
	put32(f + o, NCTYPE_ATTRIBUTE); o += 4;  /* gatt_list, 1 attribute */
	put64(f + o, 1); o += 8;
	put64(f + o, 1); o += 8;                 /*   name length = 1 */
	f[o++] = 'A'; f[o++] = 0; f[o++] = 0; f[o++] = 0; /* 'A' + padding */
	put32(f + o, 2); o += 4;                 /*   type = NC_CHAR */
	put64(f + o, 0); o += 8;                 /*   nelems = 0 */
	put32(f + o, 0); o += 4;                 /* var_list ABSENT */
	put64(f + o, 0); o += 8;
	return o;
}

static void
write_file(const char *path, unsigned char *f, size_t n) {
	FILE *fp = fopen(path, "wb");
	if (fp == NULL) {
		fprintf(stderr, "cannot write %s\n", path);
		exit(1);
	}
	fwrite(f, 1, n, fp);
	fclose(fp);
}

static int
check_rejected(const char *path, unsigned char *f, size_t n, const char *what) {
	int ncid, err, nerrs = 0;
	write_file(path, f, n);
	err = nc_open(path, NC_NOWRITE, &ncid);
	if (err != NC_ERANGE) {
		printf("FAIL: %s count 2^61: expected NC_ERANGE, got %d (%s)\n",
		       what, err, nc_strerror(err));
		nerrs++;
	}
	/* Deliberately not closed when the open unexpectedly succeeds: the
	 * state behind the handle is corrupt in that case. */
	return nerrs;
}

int
main(void) {
	unsigned char f[128];
	size_t n;
	int ncid, natts = 0, err, nerrs = 0;

#ifdef NETCDF_ENABLE_CDF5

	/* 1. Attribute list claiming 2^61 entries: the product wraps. */
	n = build_file(f, 0, 0, NCTYPE_ATTRIBUTE, COUNT_WRAPS, 0, 0);
	nerrs += check_rejected(FILE_ATTACK_GATT, f, n, "gatt");

	/* 2. Dimension list with the same count: pins the existing guard. */
	n = build_file(f, NCTYPE_DIMENSION, COUNT_WRAPS, 0, 0, 0, 0);
	nerrs += check_rejected(FILE_ATTACK_DIM, f, n, "dim");

	/* 3. Variable list with the same count: pins the existing guard. */
	n = build_file(f, 0, 0, 0, 0, NCTYPE_VARIABLE, COUNT_WRAPS);
	nerrs += check_rejected(FILE_ATTACK_VAR, f, n, "var");

	/* 4. Control: a valid one-attribute file still opens. */
	n = build_control(f);
	write_file(FILE_CONTROL, f, n);
	err = nc_open(FILE_CONTROL, NC_NOWRITE, &ncid);
	if (err != NC_NOERR) {
		printf("FAIL: valid file: expected NC_NOERR, got %d (%s)\n",
		       err, nc_strerror(err));
		nerrs++;
	} else {
		err = nc_inq_natts(ncid, &natts);
		if (err != NC_NOERR || natts != 1) {
			printf("FAIL: valid file: expected 1 attribute, got err=%d natts=%d\n",
			       err, natts);
			nerrs++;
		}
		err = nc_close(ncid);
		if (err != NC_NOERR) {
			printf("FAIL: valid file: nc_close returned %d (%s)\n",
			       err, nc_strerror(err));
			nerrs++;
		}
	}

	(void) remove(FILE_ATTACK_GATT);
	(void) remove(FILE_ATTACK_DIM);
	(void) remove(FILE_ATTACK_VAR);
	(void) remove(FILE_CONTROL);

	if (nerrs) {
		printf("FAIL: %d error(s) in tst_cdf5_attr_nelems\n", nerrs);
		return 1;
	}
	printf("PASS: tst_cdf5_attr_nelems\n");
	return 0;

#else  /* NETCDF_ENABLE_CDF5 */
	printf("SKIP: tst_cdf5_attr_nelems requires CDF-5 support\n");
	return 0;
#endif /* NETCDF_ENABLE_CDF5 */
}
