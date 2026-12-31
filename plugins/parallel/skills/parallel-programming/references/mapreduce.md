# MapReduce: group and aggregate by key

## Contents

- [Is it the right pattern](#is-it-the-right-pattern)
- [Phases and what limits each](#phases-and-what-limits-each)
- [Shuffle with MPI](#shuffle-with-mpi)
- [Combiner](#combiner)
- [Balance](#balance)
- [Hash or sort](#hash-or-sort)
- [Threads in one node](#threads-in-one-node)
- [Failures and frameworks](#failures-and-frameworks)
- [Checks](#checks)
- [Measured example](#measured-example)
- [Sources](#sources)

Word count, group-by, inverted index, log statistics, histograms with unknown keys: map every input
piece to (key, value) pairs, bring equal keys together, reduce each group. The Robey and Zamora book
has no chapter on it; this file follows the 2004 paper and current practice.

## Is it the right pattern

| Keys and data | Use |
| --- | --- |
| keys are small integers (bins, bytes, categories) | one dense array per rank and `MPI_Reduce`; no shuffle |
| all ranks need their part of a dense result | `MPI_Reduce_scatter_block` |
| unknown or many keys, C, C++ or Fortran, cluster with MPI | hash shuffle with `MPI_Alltoallv` (below) |
| fits one node | threads first; a cluster adds network cost |
| data in HDFS or object storage, long jobs, nodes that fail, SQL-like steps | Spark or another framework, not hand-written MPI |
| many passes over the same data | keep it in memory between passes; plain MapReduce reads it again every time |

## Phases and what limits each

- **Map** needs no communication. Usual limits: reading files, parsing, uneven pieces.
- **Shuffle** is all-to-all: every rank may send to every other one. Usual limit: bytes on the
  network, so send less (combiner, compact records).
- **Reduce** is parallel over keys, serial within one key unless the operation is associative.

Name the limit from separate times for the three phases, maximum over ranks, before changing code.

## Shuffle with MPI

Common first version: every rank counts its part, then `MPI_Gatherv` to rank 0, which merges
everything. Only the map is parallel. The merge is serial (Amdahl), and rank 0 needs memory for all
partial results. Fix it with an owner for every key:

1. `owner = hash(key) % ranks`, with the same hash function on every rank.
2. Count the bytes per destination, `MPI_Alltoall` the counts, build displacements.
3. Pack, `MPI_Alltoallv`, add the received records to a new table.
4. Output: every rank writes its own part (`parallel-io.md`). For a top k, every rank sends its k
   best **after** the shuffle. Before it the counts are partial, and a frequent key can be missing
   from every local list.

Traps:

- **Same hash bits twice.** If the owner is `hash % ranks`, the slot is `hash % slots`, and both numbers
  share a factor (two powers of two, for example), the keys of one rank crowd into few slots. Take the
  owner from other bits.
- **`int` counts and displacements.** They overflow above 2 GiB per rank with `MPI_BYTE`. Check the
  sums, on the receiving side too. MPI 4.0 has `MPI_Alltoallv_c` (`MPI_Count` counts, `MPI_Aint`
  displacements); older libraries need more ranks, several rounds or a larger datatype.
- **Fixed-size keys** such as `char word[64]` waste most of the bytes and silently cut or merge long
  keys. Send count, length and letters.
- **Peak memory:** table, send buffer, receive buffer and new table. Free the first table after
  packing; use several rounds if it still does not fit.
- `MPI_BYTE` records need the same byte order on all ranks.
- One `MPI_Bcast` per file name costs a round of latency per file. Pack the names into one message.

## Combiner

Aggregate on each rank before the shuffle. Then a rank sends a key at most once.

- Valid only for associative and commutative operations: sum, minimum, maximum, count.
- Mean: send (sum, count), never the mean of means. Median and exact distinct counts have no small
  partial result: send the values, or accept an approximation such as a sketch.
- It saves much when keys repeat, little when most keys are unique. Look at pairs per distinct key.
- Update a hash table while reading; do not store a list of (word, 1) pairs first.
- Floating-point sums change with the number of ranks: `global-sums.md`.

## Balance

- **Input:** split by bytes, not by files; sizes often differ by a factor of 1000. Give a record to
  the piece in which it starts: skip a partial record at the start, read past the end to finish the
  last one. Equal bytes are still only roughly equal work.
- **Slow nodes or uneven work:** make many more pieces than ranks and hand them out as ranks become
  free (a coordinator, or `MPI_Fetch_and_op` on a shared counter). The paper uses pieces of 16 to
  64 MB, and starts copies of the last tasks to beat slow machines.
- **Keys:** a hash spreads the number of keys, not the number of values. With a combiner a frequent
  key costs its owner at most one record per rank. Without one (joins, lists of values), it can
  overload one rank: split the hot key over several ranks and merge in a second step.
- Report maximum and mean over ranks for time, bytes and keys.

## Hash or sort

Grouping needs equal keys together, not order. Default to a hash table in memory. Sort when the
output must be ordered or the data does not fit in memory (sorted runs on disk, then a merge).
For a globally sorted result, partition by key ranges taken from a sample instead of by hash. When
the user asks which is faster, measure both on their data: it depends on the number of distinct
keys.

## Threads in one node

- Start with one table per thread, then merge **in parallel**: thread `t` merges partition `t` of
  all tables. A `critical` around a shared table makes the program serial.
- Memory is threads times keys. With many distinct keys, partition the input first or use one shared
  concurrent table. A 2025 study finds that a purpose-built shared table can match or beat
  partitioning with many keys, and that one very frequent key favors local aggregation. Measure with
  the real key distribution.
- `strtok`, and `isalpha` with a negative `char`, are wrong here: the first has hidden shared state,
  the second is undefined. Use a small scanner or `strtok_r`, and cast to `unsigned char`.
- Phoenix++ (2011) is a C++ MapReduce for shared memory; read it for its design.
- GPU: sort by key, then reduce by key, with Thrust or CUB (`gpu-programming.md`).

## Failures and frameworks

- MapReduce frameworks run a lost task again. That works because map and reduce are deterministic and
  output appears by an atomic rename. A plain MPI job usually ends when one rank dies: use restart
  files (`batch-jobs.md`) or keep jobs short.
- Google said in 2014 that it [no longer used MapReduce][google] internally. The pattern lives on in
  Spark, Flink, Beam and SQL engines. Hadoop still gets releases (3.5.0, April 2026).
- Spark: `reduceByKey` or `aggregateByKey` combine before the shuffle, `groupByKey` does not.
  Adaptive execution, on by default since 3.2, can split skewed partitions in joins.
- MR-MPI (Sandia) is a C++ library on top of MPI. Its manual is from 2014, so check that it still
  builds before you depend on it.

## Checks

- Compare the full output with an independent count, not with the one-rank run only. For words, with
  `LC_ALL=C` (`echo` keeps the words of two files apart; `sed` drops the empty line that `tr` makes
  of leading punctuation):

  ```sh
  for f in *.txt; do tr -cs 'A-Za-z' '\n' < "$f"; echo; done |
    tr 'A-Z' 'a-z' | sed '/^$/d' | sort | uniq -c
  ```

- Pairs produced by all maps equal the sum of all reduced counts. This misses a key that ended up on
  two ranks, so compare the number of distinct keys too.
- Inputs: an empty file, no newline at the end, a record longer than a piece, more ranks than records,
  bytes above 127.
- A file that cannot be opened must stop the job. Skipping it gives a wrong total without a message.
- Define the key first ("don't", "well-known", accents). Two programs with different rules never agree.
- Break ties in a fixed order, so that the output does not depend on the rank count.
- A speedup against a serial program needs a wall clock finer than `time()` in both, the same input
  and the same state of the file cache.

## Measured example

`examples/mpi-wordcount/`: split by bytes, combiner, hash shuffle; `--root` sends everything to rank
0. Measured on one desktop with Open MPI 6.0 (release candidate): 1.7 GB in 2808 files, already in
the file cache, 208.7 million words, 9.1 million distinct, two runs each, times are the maximum over
ranks.

| Ranks | Map | Shuffle and reduce by owner | Same with `--root` |
| --- | --- | --- | --- |
| 1 | 7.6 s | 1.25 s | 1.25 s |
| 2 | 4.8 s | 0.81 s | 1.15 s |
| 4 | 2.5 s | 0.63 to 0.72 s | 1.17 to 1.21 s |
| 6 | 1.6 to 1.7 s | 0.59 s | 1.19 to 1.21 s |

- The merge on rank 0 does not get faster, and its share of the time grows with every rank.
- The combiner turned 208.7 million pairs into 9.1 million records on one rank.
- Splitting the same files by count would give one of 6 ranks 2.1 times the mean number of bytes, and
  one of 16 ranks 4.4 times (computed from the file sizes).
- Not tested: several nodes, where the network makes the shuffle more expensive.

## Sources

- Dean and Ghemawat, [MapReduce: Simplified Data Processing on Large Clusters][paper], OSDI 2004
- MPI 5.0, [all-to-all](https://www.mpi-forum.org/docs/mpi-5.0/mpi50-report/node130.htm)
- Xue and Marcus, [parallel group-by with shared hash tables](https://arxiv.org/abs/2505.04153), 2025
- Talbot, Yoo and Kozyrakis, [Phoenix++][phoenix], 2011
- [MR-MPI](https://sjplimp.github.io/mapreduce/doc/Manual.html),
  [Spark RDD guide](https://spark.apache.org/docs/latest/rdd-programming-guide.html),
  [Hadoop releases](https://hadoop.apache.org/releases.html)

[google]: https://www.i-programmer.info/news/141-cloud-computing/7471-google-moves-on-from-mapreduce-launches-cloud-dataflow.html
[paper]: https://research.google/pubs/mapreduce-simplified-data-processing-on-large-clusters/
[phoenix]: https://web.stanford.edu/~kozyraki/publication/2011-phoenix-mapreduces
