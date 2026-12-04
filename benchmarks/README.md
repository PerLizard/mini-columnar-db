# Scan benchmark

Build and run from the repository root:

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DENABLE_SANITIZERS=OFF -DBUILD_BENCHMARKS=ON -DBUILD_TESTING=OFF
cmake --build build-release --target mini_db_benchmark -j2
./build-release/mini_db_benchmark
```

`scan_benchmark.cpp` generates identical data in a vector and a `Table` for 100,000,
1,000,000 and 10,000,000 rows, rebuilding both representations for each size
using `std::mt19937` with seed 42. Prices are uniform in [0, 100000), volumes in
[0, 100), and symbol IDs in [0, 999]. All four fields are checked for equality
before timing, after checking that all four column sizes equal the row count.
Standard library distribution implementations may differ across
toolchains; the seed reproduces the inputs within the same implementation.

`scan_queries.cpp` implements A (one row scan), B (one column scan), C
(`filterIndices` followed by `sumSelected`), and D (`sumWhere`).
Query functions are compiled separately
from the runner, with LTO disabled. Generation, schema lookup, validation and
printing are outside the timed intervals. C includes allocation, population and
destruction of its intermediate index vector.

For each threshold, every variant gets 3 warmups and 24 timed runs measured with
`steady_clock`. All 24 execution-order permutations of four variants are used
once during measurement, so each variant occupies each position six times.
Times are sorted once; p25, median and p75 use linear interpolation at
`p * (n - 1)` (p = 0.25, 0.5, 0.75). The median remains the average of
the two middle samples.
Every returned sum, including warmups, is checked against an untimed reference
sum and added to a printed checksum. The `expected_sum` output field is that reference
sum. A mismatch or non-finite result fails the run.
No operators or storage classes are modified for this benchmark.

## Initial results

Historical baseline with three variants, 3 warmups and 18 measurements, using
all six permutations three times.

Measured on AMD Ryzen 5 5600H, x86-64, with GCC 15.2.0
(`Ubuntu 15.2.0-16ubuntu1`), Release, no sanitizers or LTO.
`sizeof(Trade) = 32` bytes. Commands are shown above.

| Threshold | Variant | Rows | Matched | Median, ms | Million rows/s | Expected sum |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| > 90000 | A row scan | 1000000 | 99341 | 1.74869 | 571.857 | 4967433.3516813191 |
| > 90000 | B column scan | 1000000 | 99341 | 1.18136 | 846.485 | 4967433.3516813191 |
| > 90000 | C operators | 1000000 | 99341 | 1.65725 | 603.411 | 4967433.3516813191 |
| > 10000 | A row scan | 1000000 | 899734 | 1.73262 | 577.161 | 44997348.774339892 |
| > 10000 | B column scan | 1000000 | 899734 | 1.52206 | 657.003 | 44997348.774339892 |
| > 10000 | C operators | 1000000 | 899734 | 3.12536 | 319.964 | 44997348.774339892 |

Actual selectivities: 9.9341% and 89.9734%. Checksums over all 21 runs per
variant: 104316100.38530773 and 944944324.26113808 respectively; all variants agreed.

In this run B was about 1.48 times faster than A at low selectivity and 1.14 times
faster at high selectivity. C took about 1.40 and 2.05 times as long as B.
The intermediate indices and second pass are a plausible source of that overhead;
this benchmark does not isolate their individual costs. These are warm repeated
scans on one machine without CPU affinity or frequency control, so the results
are a baseline rather than a general claim about either storage layout.

## Repeat measurement with sumWhere

Same machine, compiler, build command and data as above; 3 warmups and 24
measurements per variant, using all 24 permutations. The existing target still
compiles query functions separately with `-fno-lto` and links with `-fno-lto`.

| Threshold | Variant | Rows | Matched | Median, ms | Million rows/s | Expected sum |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| > 90000 | A row scan | 1000000 | 99341 | 1.63433 | 611.872 | 4967433.3516813191 |
| > 90000 | B column scan | 1000000 | 99341 | 1.17292 | 852.572 | 4967433.3516813191 |
| > 90000 | C operators | 1000000 | 99341 | 1.5227 | 656.729 | 4967433.3516813191 |
| > 90000 | D sumWhere | 1000000 | 99341 | 1.17162 | 853.520 | 4967433.3516813191 |
| > 10000 | A row scan | 1000000 | 899734 | 1.69632 | 589.510 | 44997348.774339892 |
| > 10000 | B column scan | 1000000 | 899734 | 1.5439 | 647.711 | 44997348.774339892 |
| > 10000 | C operators | 1000000 | 899734 | 3.11671 | 320.851 | 44997348.774339892 |
| > 10000 | D sumWhere | 1000000 | 899734 | 1.53708 | 650.584 | 44997348.774339892 |

All results agreed with the reference. Checksums over all 27 runs per variant
were 134120700.49539566 and 1214928416.9071774 respectively.
D was close to B at both selectivities and about 1.30 and 2.03 times faster
than C in this run. The small B/D differences do not establish a performance
advantage; both execute a single scan without materializing indices.


## Scaling experiment

The runner now measures all three sizes, each with seed 42 reset so the smaller
inputs are prefixes of the larger inputs. Query algorithms and compiler flags
are unchanged. Each size is destroyed before generating the next one.
Three complete processes were run sequentially on the same machine with GCC
15.2.0, Release, without sanitizers or LTO:

```sh
cmake --build build-release --target mini_db_benchmark -j2
mkdir -p benchmarks/results
for run in 1 2 3; do
    ./build-release/mini_db_benchmark > benchmarks/results/scaling-run-$run.txt
done
```

The command above writes the raw output for each local run to
`benchmarks/results/`. The table records all three measured runs in milliseconds
as **median [p25, p75]**. Each set of quartiles describes the 24 measurements
within its own process.

| Rows | Threshold | Variant | Run 1 | Run 2 | Run 3 |
| ---: | ---: | --- | ---: | ---: | ---: |
| 100000 | > 90000 | A row scan | 0.1118 [0.1116, 0.1119] | 0.1355 [0.1259, 0.1405] | 0.1325 [0.1224, 0.1477] |
| 100000 | > 90000 | B column scan | 0.1109 [0.1107, 0.1115] | 0.1111 [0.1106, 0.1115] | 0.1126 [0.1119, 0.1140] |
| 100000 | > 90000 | C operators | 0.1325 [0.1321, 0.1328] | 0.1330 [0.1326, 0.1350] | 0.1355 [0.1339, 0.1371] |
| 100000 | > 90000 | D sumWhere | 0.1108 [0.1106, 0.1113] | 0.1112 [0.1109, 0.1120] | 0.1121 [0.1114, 0.1127] |
| 100000 | > 10000 | A row scan | 0.1193 [0.1192, 0.1194] | 0.1206 [0.1196, 0.1263] | 0.1275 [0.1237, 0.1305] |
| 100000 | > 10000 | B column scan | 0.1472 [0.1468, 0.1512] | 0.1469 [0.1445, 0.1527] | 0.1495 [0.1486, 0.1500] |
| 100000 | > 10000 | C operators | 0.2316 [0.2314, 0.2318] | 0.2331 [0.2295, 0.2382] | 0.2401 [0.2372, 0.2442] |
| 100000 | > 10000 | D sumWhere | 0.1473 [0.1471, 0.1476] | 0.1472 [0.1449, 0.1504] | 0.1500 [0.1491, 0.1527] |
| 1000000 | > 90000 | A row scan | 1.6276 [1.6070, 1.6459] | 1.5701 [1.5559, 1.6151] | 1.6719 [1.6520, 1.7280] |
| 1000000 | > 90000 | B column scan | 1.1454 [1.1317, 1.1571] | 1.1478 [1.1295, 1.1585] | 1.1791 [1.1727, 1.1893] |
| 1000000 | > 90000 | C operators | 1.5169 [1.4717, 1.5621] | 1.5029 [1.4769, 1.5317] | 1.5996 [1.5806, 1.6289] |
| 1000000 | > 90000 | D sumWhere | 1.1425 [1.1281, 1.1520] | 1.1369 [1.1200, 1.1614] | 1.1724 [1.1701, 1.1764] |
| 1000000 | > 10000 | A row scan | 1.6286 [1.6194, 1.6615] | 1.5992 [1.5896, 1.6178] | 1.6826 [1.6500, 1.7673] |
| 1000000 | > 10000 | B column scan | 1.4860 [1.4688, 1.5172] | 1.4650 [1.4572, 1.4758] | 1.5104 [1.5062, 1.5129] |
| 1000000 | > 10000 | C operators | 2.9838 [2.9417, 3.0839] | 2.9532 [2.9071, 3.0018] | 3.1310 [3.0573, 3.2311] |
| 1000000 | > 10000 | D sumWhere | 1.5042 [1.4833, 1.5197] | 1.4818 [1.4768, 1.5072] | 1.5368 [1.5308, 1.5418] |
| 10000000 | > 90000 | A row scan | 15.7134 [15.5418, 15.9795] | 15.8655 [15.7651, 15.9543] | 16.8502 [16.5871, 17.0204] |
| 10000000 | > 90000 | B column scan | 12.3166 [12.2163, 12.4008] | 12.4431 [12.4042, 12.5686] | 12.4743 [12.4263, 12.5346] |
| 10000000 | > 90000 | C operators | 16.1125 [15.9714, 16.3424] | 16.3107 [16.2559, 16.3607] | 16.7271 [16.5195, 16.9472] |
| 10000000 | > 90000 | D sumWhere | 12.3173 [12.1619, 12.4364] | 12.3983 [12.2877, 12.4648] | 12.4830 [12.4233, 12.5665] |
| 10000000 | > 10000 | A row scan | 15.6907 [15.5703, 15.9734] | 16.3157 [16.1674, 16.5476] | 16.3012 [15.9741, 16.5133] |
| 10000000 | > 10000 | B column scan | 14.9365 [14.8542, 14.9897] | 15.4364 [15.3505, 15.5475] | 15.3264 [15.0427, 15.4376] |
| 10000000 | > 10000 | C operators | 126.4480 [125.7400, 127.3920] | 130.1990 [128.8750, 132.4860] | 130.9080 [128.4340, 131.5120] |
| 10000000 | > 10000 | D sumWhere | 15.2307 [15.1993, 15.4633] | 15.7116 [15.6323, 15.8146] | 15.5571 [15.2249, 15.7081] |

The CPU reports 32 KiB L1d and 512 KiB L2 per core, and 16 MiB L3. Row data
occupy about 3.2 / 32 / 320 MB for these sizes; the two scanned columns occupy
1.6 / 16 / 160 MB (decimal MB, logical payload only). Both representations
remain allocated during measurement. These sizes cross cache capacities, but
this experiment does not directly measure cache misses or isolate allocation
costs, CPU frequency changes or scheduling effects.

Across the three processes, B and D remain close at every size. At 100,000 rows
and ~90% selectivity, A is faster (median 0.119–0.128 ms versus B's
0.147–0.150 ms), so the column layout does not win universally. At 10 million
rows, B takes 12.32–12.47 ms at ~10% selectivity versus A's 15.71–16.85 ms.
At ~90%, C grows to 126.45–130.91 ms while B and D remain around 15–16 ms.
The index vector for ~9 million matches alone contains about 72 MB of indices
on this 64-bit platform, before spare capacity and reallocation overhead.
Allocation and memory traffic are plausible contributors; cache counters or
allocation profiling would be needed to attribute the slowdown precisely.
