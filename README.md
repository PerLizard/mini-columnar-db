![C++ CI](https://github.com/PerLizard/mini-columnar-db/actions/workflows/ci.yml/badge.svg)

# Mini Columnar DB

A header-only C++20 engine for analytical queries on in-memory tables.
Each typed column stores its values in a `std::vector<T>`. Row insertion validates
the schema and rolls back partial writes if a copy or allocation fails.
The [demo](src/main.cpp) filters trades and computes total traded value by symbol.

## Query operators

| Operation | C++ API |
| --- | --- |
| Find matching row indices | [`filterIndices`](include/Filter.h) |
| Copy selected rows from a column | [`selectRows`](include/Projection.h) |
| Combine two columns element by element | [`transformColumns`](include/Transform.h) |
| Sum selected values, optionally grouped by key | [`sumSelected`, `groupSumSelected`](include/Aggregate.h) |
| Filter and sum in a single pass | [`sumWhere`](include/Aggregate.h) |

The sum operators accumulate in the value column's type. A signed integer
sum outside that type's range throws `std::overflow_error` at the first
overflowing addition. Unsigned sums wrap modulo the type's range.
Floating-point sums use ordinary sequential addition.

Queries use the C++ API. SQL, persistence and internal locking are outside
the project's scope.

## Scan benchmarks

On 10 million synthetic trades with 90% of rows matching, `sumWhere` took
**15.2–15.7 ms** versus **126.4–130.9 ms** for `filterIndices` followed by
`sumSelected` (median times across three runs, Ryzen 5 5600H, GCC 15.2, Release).
The fused scan avoids storing about 9 million indices. A hand-written column
loop took 14.9–15.4 ms on the same workload.

See the [benchmark commands and results](benchmarks/README.md)
for row and column scans at three sizes and two selectivities.

## Build and test

Requires a C++20 compiler and CMake 3.16 or newer. When tests are enabled,
CMake downloads GoogleTest 1.16.0; the initial download requires internet access.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

For GCC and Clang, enable AddressSanitizer and UndefinedBehaviorSanitizer with:

```sh
cmake -S . -B build-sanitize -DCMAKE_BUILD_TYPE=Debug -DENABLE_SANITIZERS=ON
cmake --build build-sanitize
ctest --test-dir build-sanitize --output-on-failure
```

To build without tests, add `-DBUILD_TESTING=OFF` during configuration.

## Run the demo

After building, run `./build/mini_db` from the repository root. The demo creates
a small in-memory table and uses the C++ query operators to evaluate
`SUM(price * volume)` by symbol for trades with `price > 1000`.
The sample includes a trade priced at exactly 1000, which the filter excludes.
The output is sorted by symbol.

```text
symbol SUM(price * volume)
BTC 29280.00
ETH 6800.00
```

## C++ API example

```cpp
#include "Table.h"

#include <string>

int main() {
    Table table;
    table.addColumn<int>("id");
    table.addColumn<std::string>("symbol");
    table.addColumn<double>("price");

    table.appendRow(1, std::string{"BTC"}, 65000.0);
    table.appendRow(2, std::string{"ETH"}, 3500.0);

    const auto& symbols = table.getColumn<std::string>("symbol");
    const auto& symbol = symbols.get(0); // "BTC"
    (void)symbol;
    return table.rowCount() == 2 ? 0 : 1;
}
```

## Table contracts

### Schema and column access

| Method | Behavior and exceptions |
| --- | --- |
| `addColumn<T>(name)` | Appends an empty column. A duplicate name throws `std::invalid_argument`. Adding a new column after the first row throws `std::logic_error`. If allocation fails, the addition is rolled back and the exception propagates. |
| `getColumn<T>(name)` | Returns a const reference to the column. A missing name throws `std::out_of_range`. An incorrect `T` throws `std::bad_cast`. |
| `hasColumn(name)` | Checks whether the name exists. |
| `columnCount()` | Returns the number of columns; `noexcept`. |
| `rowCount()` | Returns the first column's size, or `0` if there are no columns. The method is `noexcept`. |

Arguments to `appendRow` follow column insertion order, regardless of name order
in the hash table. Define the schema before inserting the first row.
Inserting rows through `appendRow` keeps all columns the same length.

### appendRow validation

Validation happens before any insertion:

1. If there are no columns, throws `std::logic_error`, even for `appendRow()`.
2. If the number of values differs from the number of columns, throws `std::invalid_argument`.
3. If any type does not match, throws `std::invalid_argument`.

These errors leave the table untouched. Argument types are compared after
applying `std::decay_t`: references and top-level `const` are removed, and arrays
decay to pointers. Implicit conversions between types are not performed:

```cpp
// For columns int, std::string, double:
table.appendRow(1, std::string{"BTC"}, 65000.0); // OK
table.appendRow(1, "BTC", 65000.0);              // Error: const char*, not std::string
table.appendRow(1, std::string{"BTC"}, 65000);   // Error: int, not double
```

### Exceptions and rollback

After validation, values are appended from left to right. The successful insertion
counter advances only after `appendValue` returns. If an insertion throws,
the last value is removed from each previously updated column, and the original
exception is rethrown.

For supported copyable types, this restores the table's sizes and logical values
to their state before the call. For example, if the third insertion fails to
allocate memory, the first two insertions are undone. Vector capacities may
remain increased; rollback does not restore references that were invalidated.

Rollback covers the table's data. It does not undo side effects of user-defined
copy constructors, argument evaluation before the call, or changes to external
objects. Do not pass references to elements of this same table if an earlier
insertion could invalidate them by reallocating storage.

`Column<T>::append(const T&)` copies its argument, even when passed an rvalue.

## Column and element type contracts

| Method | Behavior |
| --- | --- |
| `append(const T&)` | Copies a value to the end; copying or allocation may throw. |
| `get(index) const` | Returns `bool` by value for Boolean columns and `const T&` otherwise. Throws `std::out_of_range` if `index >= size()`. |
| `size()`, `empty()` | Query the size; `noexcept`. |
| `popBack()` | Removes the last value; does nothing if the column is empty; `noexcept`. |

Use ordinary value types without references or top-level `const`, suitable for
storage in `std::vector`. The current `append` requires copying; insertion of
move-only types such as `std::unique_ptr<int>` is not supported. Element
destructors must not throw: rollback removes values through `noexcept popBack()`.

A reference returned by `getColumn` remains valid when other columns are added:
columns themselves live in separate objects owned by `unique_ptr`.
References returned by `Column::get` follow `std::vector` rules: reallocation
during `append` invalidates all element references, and `popBack` invalidates
the reference to the removed element. Destroying the table invalidates references
to its columns and elements. Concurrent reads and writes require external
synchronization.

## Formatting

Formatting rules are defined in `.clang-format`.
To apply formatting manually:

```sh
git ls-files -z -- '*.cpp' '*.h' | xargs -0 -r clang-format -i
```

CI checks the build, tests, and formatting. The `clang-format --dry-run --Werror`
check reports formatting violations without changing files.
