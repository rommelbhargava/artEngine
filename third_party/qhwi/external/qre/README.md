# QRE

[![License](https://img.shields.io/badge/License-BSD--3--Clause--Clear-blue.svg)](LICENSE.txt)
[![PRs Welcome](https://img.shields.io/badge/PRs-welcome-brightgreen.svg)](CONTRIBUTING.md)

QRE (pronounced "core") is a supplement to the C/C++ standard libraries that provides additional containers and support functions
specifically designed for use in real-time graphics applications.

## Building
QRE is a CMake-based project that is intended to be built alongside a dependent project with `add_subdirectory` (or similar).

A dependent CMake target can include and link QRE with:

```cmake
add_subdirectory(path/to/qre)
target_link_libraries(my_target PRIVATE qre)
```

On Linux, install the libbsd development headers before configuring the project. On Debian/Ubuntu systems, install `libbsd-dev`.

## Use
QRE is divided into several sections, each with multiple headers. Primary documentation for these sections is in the headers themselves.

## Math
Math-related libraries.

| Header File | Description |
|-|-|
| vecmath | Vector ("3D") math. |
| hash | FNV-1a hash implementations. |
| random | Random-number generation. |
| float4 | Platform-independent SIMD support. Wraps both NEON and SSE. |

## Memory
Custom memory containers.

| Header File | Description |
|-|-|
| align | Low-level pointer and value alignment utilities (`AlignUp`, `AlignDown`, `IsAligned`, `OffsetToPointer`, etc.). |
| BumpAllocator | Linear bump allocator with scoped rewind support (`MemArena`). Constructs and destructs non-trivial types automatically. |
| FreeList | Bitmap-based O(1) slot allocator for fixed-capacity integer indices. |
| IntrusiveList | Circular intrusive doubly-linked list. Also includes `IntrusiveHashTable` — a chaining hash table backed by `BumpAllocator`. |
| ObjectPool | Fixed-capacity pool allocator. Can allocate and free objects in any order. |
| RefCountPtr | Intrusive reference-counted smart pointer with atomic reference counting. |
| RelPtr | Position-independent relative pointer (`RelPtr<T>`) and array (`RelArray<T>`) for relocatable or serializable data structures. |
| StaticVector | Like `std::vector`, but with a compile-time fixed capacity and no heap allocation. |
| StaticQueue | Like `std::queue`, but with a compile-time fixed capacity (ring buffer). Supports `force_push` to overwrite the oldest element when full. |

## OS
Operating system utilities.
| Header File | Description |
|-|-|
| os | Logging, memory-mapped I/O, and path manipulation. |
| threads | Thread pool class. |

## Text
Text processing.

| Header File | Description |
|-|-|
| json | JSON reader/writer. |
| lexer | C/C++-style lexer. |
| textutil | Safer string manipulation functions that replace sprintf, strncpy, etc. |
| unicode | Converters to and from UTF-8/UTF-16/UCS-4. |

## Miscellaneous
Utility headers that don't fit a single category.
| Header File | Description |
|-|-|
| algorithm | Additional STL-style algorithms, including a three-way-comparison `binary_search` that returns an iterator (unlike `std::binary_search` which returns bool). |
| configurationfile | Typed key=value configuration file reader. Supports bool, int, float, double, string, and enum parameters with registered defaults. |
| image | Image file loading and storing (PNG, JPG, DDS, EXR). Includes a comprehensive `ImageFormat` enum covering uncompressed, BCn, ETC2, ASTC, and depth/stencil formats, plus format info queries and size/pitch calculations. |

## Third-party

Bundled dependencies available under `include/qre/thirdparty/`.

| Header | Description |
|-|-|
| nlohmann/json | [nlohmann/json](https://github.com/nlohmann/json) single-header JSON library. |


## Documentation

QRE API documentation is maintained primarily in the public headers under `include/qre/`.

To generate HTML API documentation, install Doxygen and run:

```
doxygen Doxyfile
```

Open `docs/api/html/index.html`.

## Testing

To run the unit tests for QRE, run the following commands:

```
cmake -S . -B build -DQRE_BUILD_UNIT_TESTS=ON
cmake --build build --target qre_test --config=Debug
cd build
ctest --output-on-failure -C Debug
```

## Generating Coverage Reports

To generate a code coverage report for QRE, run the following commands:

```
cmake -S . -B build -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_FLAGS="--coverage -g -O0" -DCMAKE_C_FLAGS="--coverage -g -O0" -DQRE_BUILD_UNIT_TESTS=ON
cmake --build build --target qre_test --config=Debug
cd build
ctest --output-on-failure -C Debug
gcovr -r .. --html --html-details -o CoverageReport.html
```

Open `build/CoverageReport.html` from the repository root.

Note: Unused `inline` and `constexpr` functions will not be considered by gcov when calculating the coverage percentage because gcov uses runtime data to calculate coverage. `inline` and `constexpr` functions can be evaluated at compile time.

## Contributors

Thanks to everyone who has contributed to QRE:

- Alan Hickman
- Francesco Giancane
- Gauthier Germain
- Gayatri Dhore
- Janardhan Haryadi Ramesh
- Jeffrey Moguillansky
- Kashyap Rajpal
- Luka Pandza
- Mark Feldman
- Mark Golden
- Mauricio Maurer
- Rommel Bhargava
- Ronan Quill
- Viggo Falster
- Wade Lutgen

## Contributing

We welcome contributions! Please see our [Contributing Guide](CONTRIBUTING.md) for details on how to submit pull requests, build the project locally, and adhere to our coding standards.

Please note that this project is released with a [Contributor Code of Conduct](CODE-OF-CONDUCT.md). By participating in this project, you agree to abide by its terms.

## License

This project is licensed under the BSD-3-Clause-Clear License. See [LICENSE.txt](LICENSE.txt) for details.
