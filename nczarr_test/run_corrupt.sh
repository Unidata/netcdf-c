#!/bin/sh

# Test various kinds of corrupted files


if test "x$srcdir" = x ; then srcdir=`pwd`; fi 
. ../test_common.sh

. "$srcdir/test_nczarr.sh"

set -e

s3isolate "testdir_corrupt"
THISDIR=`pwd`
cd $ISOPATH

export NCLOGGING=WARN

testnoshape1() {
  echo "*** testing no shape (zip)"
  zext=file
  rm -fr ./ref_noshape.file
  unzip ${srcdir}/ref_noshape.file.zip
  fileargs ${ISOPATH}/ref_noshape "mode=zarr,$zext"
  rm -f tmp_noshape1_${zext}.cdl
  ${NCDUMP} $flags $fileurl > tmp_noshape1_${zext}.cdl
}

testnoshape2() {
  echo "*** testing no shape (s3)"
  # Test against the original issue URL
  rm -f tmp_noshape2_gs.cdl
  fileurl="https://storage.googleapis.com/cmip6/CMIP6/CMIP/NASA-GISS/GISS-E2-1-G/historical/r1i1p1f1/day/tasmin/gn/v20181015/#mode=zarr,s3&aws.profile=no"
  ${NCDUMP} -h $flags $fileurl > tmp_noshape2_gs.cdl
}


test_numpy_scalars() {
  # in zarr + numpy an adimensional array is a scalar - check issue #3108
  # it tests these cases
  # >>> np.array(1).shape
  # ()
  # >>> np.array(1.).shape
  # ()

  name='numpy_scalars.zarr'
  
  mkdir -p $name
  cat > "$name/.zmetadata" <<-'EOF'
{
    "metadata": {
        ".zgroup": { "zarr_format": 2 },
        "float_scalar/.zarray": {
            "chunks": [], "compressor": null, "dtype": "<f8", "fill_value": 0.0, "filters": null, "order": "C",
            "shape": [], "zarr_format": 2
        },
        "int_scalar/.zarray": {
            "chunks": [], "compressor": null, "dtype": "<i8", "fill_value": 0, "filters": null, "order": "C",
            "shape": [], "zarr_format": 2
        }
    },
    "zarr_consolidated_format": 1
}
EOF

cat > expected_${name}.out <<-'EOF'
netcdf numpy_scalars {
variables:
   double float_scalar ;
           float_scalar:_FillValue = 0. ;
   int64 int_scalar ;
           int_scalar:_FillValue = 0LL ;
}
EOF

  # Ensure variable is shown
  ${NCDUMP} -h ${flags} "file://${name}#mode=zarr,file,consolidated" > result_${name}.out

  diff -w result_${name}.out expected_${name}.out

  # Test read and write
  if test "x${FEATURE_HDF5}" = xyes; then
    ${NCCOPY} "file://${name}#mode=zarr,file,consolidated" "${name}.nc"
    ${NCDUMP} -n numpy_scalars -h "${name}.nc" > copy_result_${name}.out
    diff -w copy_result_${name}.out expected_${name}.out
  fi
}

test_bad_dtype() {
  echo "*** testing bad dtype"
  name='bad_dtype'
  mkdir -p "${name}.zarr/id"
  cat > "${name}.zarr/.zgroup" <<-EOF
{"zarr_format":2}
EOF
cat > "${name}.zarr/id/.zarray" <<-EOF
{
  "chunks": [225,265],
  "compressor": null,
  "dtype": "|O",
  "fill_value": null,
  "filters": null,
  "order": "C",
  "shape": [1799,1059],
  "zarr_format": 2
}
EOF
  set +e
  "${NCDUMP}" -h "file://${name}.zarr#mode=zarr" > ncdump_dtype_output.txt 2>&1
  ret=$?
  set -e
  if test $ret -ne 0 && grep -q 'ERR: Unsupported data type detected in variable "id" (dtype="|O").' ncdump_dtype_output.txt; then
    return 0;
  fi
  return 1;
}

test_bad_dimnames() {
  echo "*** testing dimension names that do not match the shape"
  name='bad_dimnames'
  # more _ARRAY_DIMENSIONS names than dimensions
  mkdir -p "${name}_more.zarr/v"
  echo '{"zarr_format":2}' > "${name}_more.zarr/.zgroup"
  echo '{"chunks": [4], "compressor": null, "dtype": "<i4", "fill_value": 0, "filters": null, "order": "C", "shape": [4], "zarr_format": 2}' > "${name}_more.zarr/v/.zarray"
  echo '{"_ARRAY_DIMENSIONS": ["d0","d1","d2","d3","d4","d5","d6","d7"]}' > "${name}_more.zarr/v/.zattrs"
  # fewer _ARRAY_DIMENSIONS names than dimensions
  mkdir -p "${name}_fewer.zarr/v"
  echo '{"zarr_format":2}' > "${name}_fewer.zarr/.zgroup"
  echo '{"chunks": [4,4], "compressor": null, "dtype": "<i4", "fill_value": 0, "filters": null, "order": "C", "shape": [4,4], "zarr_format": 2}' > "${name}_fewer.zarr/v/.zarray"
  echo '{"_ARRAY_DIMENSIONS": ["x"]}' > "${name}_fewer.zarr/v/.zattrs"
  # more nczarr dimension_references than dimensions
  mkdir -p "${name}_refs.zarr/v"
  echo '{"zarr_format":2}' > "${name}_refs.zarr/.zgroup"
  echo '{"_nczarr_group": {"dimensions": {"x": 4}, "arrays": ["v"], "groups": []}, "_nczarr_superblock": {"version": "3.0.0", "format": 2}}' > "${name}_refs.zarr/.zattrs"
  echo '{"chunks": [4], "compressor": null, "dtype": "<i4", "fill_value": 0, "filters": null, "order": "C", "shape": [4], "zarr_format": 2}' > "${name}_refs.zarr/v/.zarray"
  echo '{"_nczarr_array": {"dimension_references": ["/x","/x","/x","/x","/x","/x","/x","/x"], "storage": "chunked"}}' > "${name}_refs.zarr/v/.zattrs"
  for f in more:zarr fewer:zarr refs:nczarr ; do
    case=`echo $f | cut -d: -f1`
    mode=`echo $f | cut -d: -f2`
    set +e
    "${NCDUMP}" -h "file://${name}_${case}.zarr#mode=${mode},file" > ncdump_${name}_${case}.txt 2>&1
    ret=$?
    set -e
    if test $ret -eq 0 || ! grep -q 'NCZarr error' ncdump_${name}_${case}.txt ; then
      echo "*** FAIL: ${name}_${case} was not rejected"
      return 1
    fi
  done
  return 0
}

# run tests
test_bad_dtype
test_bad_dimnames
test_numpy_scalars
testnoshape1
if test "x$FEATURE_S3TESTS" = xyes && test "x$FEATURE_S3_INTERNAL" = xyes ; then
    # The aws-sdk-cpp driver does not support google storage
    testnoshape2
fi
