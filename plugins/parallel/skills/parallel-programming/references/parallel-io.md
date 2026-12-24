# Parallel files: MPI-IO, HDF5, filesystems

## Contents

- [Choose the approach](#choose-the-approach)
- [MPI-IO rules](#mpi-io-rules)
- [HDF5](#hdf5)
- [Filesystem settings](#filesystem-settings)
- [Measuring](#measuring)
- [Verifying](#verifying)

## Choose the approach

| Approach | Use it when | Limit |
| --- | --- | --- |
| gather to rank 0 | the total fits into one node and I/O is rare | memory and time of one rank |
| one file per rank | scratch data for the same rank count | thousands of files strain the metadata server |
| MPI-IO, one shared file | raw arrays, checkpoints | you define and document the format |
| HDF5, NetCDF, ADIOS2 | data that others read, or that must last | one more dependency |

Estimate first: `bytes per output x outputs / filesystem bandwidth`, against the compute time.
Writing less often, in single precision or compressed, often beats tuning.

## MPI-IO rules

Adapt `examples/mpi-io-block/`: a 2D block array with halos in one file.

- Check every return code. The default handler for files is `MPI_ERRORS_RETURN`, so a failed open or
  write is silent. Check on all ranks, then `MPI_Abort`.
- Offsets are `MPI_Offset` and count bytes with the default view; after `MPI_File_set_view` they
  count in units of the etype. Convert before multiplying:
  `(MPI_Offset)row * cols * sizeof(double)`.
- Use collective calls (`_all`) for shared arrays. Every rank must call, also one with a count of 0.
- Describe the block with `MPI_Type_create_subarray` twice: once for the file, once for memory
  without halos.
- Opening with `MPI_MODE_CREATE` does not shorten an old file: call `MPI_File_set_size` first.
- A write is not visible to other ranks at once. Close the file, or use `MPI_File_sync`, a barrier
  and `MPI_File_sync`.
- Compare `MPI_Get_count` with the expected count when reading: a short file is no error.
- Counts above 2^31 - 1: use a larger datatype, or the `_c` functions of MPI 4.0.
- `native` files depend on byte order and type sizes. Write a header with a magic number and the
  sizes.

### Lost writes in Open MPI up to 5.0.5

A correct collective write of an uneven block array left zeros in the file in about 1 of 100 runs
with Open MPI 4.1.6, without any error. This fits a known locking bug in the data sieving of OMPIO,
reported for [5.0.5 and earlier](https://wordpress.cels.anl.gov/darshan/?p=1696). ROMIO showed none
in 300 runs, and neither did OMPIO without write sieving in 220. With such a version:

- upgrade, or run Open MPI 4.x with `--mca io romio321` (5.x: `romio341`), and check with
  `ompi_info`;
- verify files after writing. One passing run proves nothing here: repeat it a few hundred times.

## HDF5

- Open with a file access list: `H5Pset_fapl_mpio(fapl, comm, info)`. The library must be a parallel
  build: `h5pcc -showconfig` tells.
- Collective: creating and opening files, groups, datasets and attributes, and writing attributes.
  All ranks make the same calls with the same arguments, or the program hangs.
- Raw data is independent by default. For collective transfer create a list with
  `H5Pcreate(H5P_DATASET_XFER)`, set `H5Pset_dxpl_mpio(dxpl, H5FD_MPIO_COLLECTIVE)`, and pass it to
  `H5Dwrite` **and** `H5Dread`.
- A rank without data still calls, with `H5Sselect_none` on both dataspaces.
- Compression in parallel needs chunks, HDF5 1.10.2 or newer, and collective writes.
- Many small metadata operations: `H5Pset_all_coll_metadata_ops` and `H5Pset_coll_metadata_write`.
- Check every returned identifier (`< 0` is an error), and close them all, or the file stays open.
- Build: `find_package(HDF5 REQUIRED COMPONENTS C)` and test `HDF5_IS_PARALLEL`. HDF5 2.x builds
  with CMake only.
- This section comes from the documentation. No HDF5 program was run for it.

## Filesystem settings

- Find out what it is: `df -T .`, `mount`. NFS is not a parallel filesystem: results are slow and
  locking may be unreliable.
- Lustre: `lfs getstripe FILE`; `lfs setstripe -c 8 -S 4M DIR` applies to new files only (`-c -1`
  uses all targets). Existing files need `lfs migrate`. Few stripes for small files, more for large
  shared ones.
- Hints go into the `MPI_Info` of `MPI_File_open`: `striping_factor` and `striping_unit` work only
  at creation; `cb_nodes` and `cb_buffer_size` control the aggregators. Unknown hints are ignored
  without a message, so read them back with `MPI_File_get_info`.
- Open MPI uses OMPIO (`ompi_info | grep "MCA io"`), MPICH and most vendor libraries ROMIO. The
  `romio_...` hints do nothing in OMPIO.

## Measuring

- Time open, write, sync and close together, take the maximum over ranks, and report bytes, ranks,
  nodes and stripes.
- The page cache hides the disk: a write is often only in memory when it returns, and reading your
  own file back measures memory. Include `MPI_File_sync`, use files larger than memory, or read on
  other nodes.
- Shared filesystems vary by the hour: repeat, and report the spread. Reference tools: IOR and
  mdtest.

## Verifying

- Write the global index into every cell, read it back with a different number of ranks, and compare
  all.
- Compare the file byte for byte (`cmp`) with one written by a single rank.
- Test uneven sizes, a rank without data, an unwritable path and a truncated file.
