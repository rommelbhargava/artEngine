# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.0.0] - 2026-07-08

### Added
- Initial public release of QRE (pronounced "core").
- Math: `vecmath`, `hash`, `random`, `float4` (NEON/SSE SIMD).
- Memory: `BumpAllocator`, `FreeList`, `IntrusiveList`, `ObjectPool`, `RefCountPtr`, `RelPtr`, `StaticVector`, `StaticQueue`, `align`.
- OS: `os` (logging, memory-mapped I/O, path utilities), `threads` (thread pool).
- Text: `json`, `lexer`, `textutil`, `unicode`.
- Misc: `algorithm`, `configurationfile`, `image`.
- CI on Windows (MSVC, Clang) and Linux (GCC).
- Doxygen-based API documentation.
- BSD-3-Clause-Clear license.
