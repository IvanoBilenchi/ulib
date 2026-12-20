# uLib Changelog

All notable changes to uLib will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/).
uLib adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).


## [Unreleased]

### Added
- Concurrency support: platform-independent threads (`UThread`), atomics (`UAtomic`), mutexes
  (`ULock`), recursive mutexes (`URLock`), spin locks (`USLock`), read-write locks (`URWLock`),
  condition variables (`UCond`), semaphores (`USem`), events (`UEvent`), latches (`ULatch`),
  barriers (`UBarrier`), one-time initialization (`UOnce`), and address keyed wait queues
  (`upark.h`) to build further primitives on. Timed waits take a `UDeadline`.
- `UList`, a generic intrusive linked list.
- `ulib_init` and `ulib_deinit` for explicit library initialization and deinitialization.
- `uplatform.h`, providing platform, compiler, architecture and language detection macros.
- `UMetrics`, a platform-independent runtime metrics API.
- `ulib_assume`, an optimizer hint that asserts where assertions are enabled.
- `ULogPerfData`, `ULogPerfType`, `ulog_perf_data_span` and `ulog_perf_data_metrics`.
- `ulog_metrics` and `ulog_write_metrics`.
- `utime_stamp` and `utime_stamp_from`.
- `UTIME_NS_MAX`, `UTIME_NS_PER_{US,MS,S,MINUTE,HOUR,DAY}`.
- `ulib_hash_fib`, mapping a hash to a power of two range via Fibonacci hashing.
- `ulib_hash_mix`, for hashing unordered collections by summing mixed element hashes.
- `ULIB_NOT_FOUND`, the index returned by searches that find no element.
- `uvec_resize`, setting the number of elements in a vector.
- Assertions on the indices and ranges passed to `UVec` functions.

### Changed
- `ULIB_WARNING`, `ULIB_ERROR` and `ULIB_DEPRECATED` now take their message as a string literal.
- Renamed the `utils/doxygen/alias.py` Doxygen input filter to `utils/doxygen/input_filter.py`.
- Reworked `ubit_*` and `ulib_uint_*` APIs to be generic.
- Renamed `utime_interval_*` to `utime_span_*`.
- Renamed `uostream_write_time_interval` to `uostream_write_time_span`.
- Renamed `ulog_write_elapsed` to `ulog_write_span`.
- Renamed `ulog_elapsed` to `ulog_elapsed_to`, and the former `ulog_perf` to `ulog_elapsed`.
- `ulog_perf` is now the `ULOG_PERF` counterpart of `ulog_info` and friends,
  accepting a `ULogPerfData` pointer as its data argument.
- `ULOG_PERF` events now carry a `ULogPerfData` pointer rather than a `utime_ns` pointer.
- `ulib_str_to_int`, `ulib_str_to_uint` and `ulib_str_to_float` now return a `ulib_ret` and
  output the converted value through a pointer, rather than following `strto*` conventions.
  Negative inputs to `ulib_str_to_uint` are now rejected.
- `uistream_read_varint`, `uistream_read_svarint`, `ustring_to_int`, `ustring_to_uint` and
  `ustring_to_float` now return `ULIB_ERR_BOUNDS` if the value does not fit its type.
- `ustring_starts_with` and `ustring_ends_with` now return true for an empty affix.
- `UHash` maps hashes to buckets via Fibonacci hashing, so keys differing only in their high bits
  (e.g. strided integers or aligned pointers) no longer collide. This changes iteration order.
- `UHash` now uses linear probing and deletes entries by shifting back the ones that follow,
  rather than leaving markers. Deleting can therefore move other entries, invalidating
  their indices.
- `UHash` is split into hash sets (`UHSet(T)`, defined via `UHSET_DECL`/`UHSET_IMPL`/`UHSET_INIT`)
  and hash maps (`UHMap(T, V)`, defined via `UHMAP_DECL`), which reuse their key's set code.
- Renamed `uhash_*` to `uhset_*`/`uhmap_*`, `uhash_get` to `uhset_find`/`uhmap_find`, and
  `uhset_insert_get_existing` to `uhset_insert_or_get`.
- Hash table iteration is up to several times faster. Tables must not be modified while iterated.
- `uhset_hash` now mixes key hashes, reducing collisions between sets.
- `ulib_hash_combine` no longer collides for small or aligned hashes, such as those of integers.
- `UVEC_BINARY_SEARCH_THRESH` defaults to 8, making sorted `UVec` lookups and insertions faster.
- `uvec_index_of`, `uvec_index_of_reverse` and `uvec_sorted_index_of` return `ULIB_NOT_FOUND`
  rather than the element count, as do `uvec_index_of_min` and `uvec_index_of_max` on empty
  vectors. Check results with `uvec_index_is_valid` or against `ULIB_NOT_FOUND`.
- `uvec_set_range` requires its range to start within the vector (use `uvec_resize` to grow it).

### Removed
- `ULIB_LITTLE_ENDIAN`, superseded by `ULIB_CPU_BYTE_ORDER`.
- `ulog_ns`, superseded by `ulog_perf` and `ulog_perf_data_span`.
- `ulib_float_prev` and `ulib_float_next` (use standard `<tgmath.h>` functions).
- `ulib_hash_alloc_ptr` (use `ulib_hash_ptr`, as `UHash` no longer needs alignment stripped).
- `UHash(T)`, `UHashKey`, `UHashVal`, `UHASH_VAL_IGNORE` and the `UHASH_*` definition macros,
  superseded by `UHSet(T)` and `UHMap(T, V)`.
- `uhash_is_map` and `uhash_copy_as_set` (use `uhset_copy` with `uhmap_keys`).
- All deprecated APIs.

### Fixed
- Integer conversions silently truncating out of range values.
- `ustring_to_*` accepting the empty string.
- Miscellaneous varint encoding/decoding issues.
- Size overflows and unhandled allocation failures in `UVec`, `UHash` and `UString`.
- `UVec` range operations taking their source from the vector itself.
- `uvec_sort` falling back to insertion sort on deeply unbalanced partitions.
- Biased `uvec_shuffle` and `urand_shuffle`.
- Misaligned inline storage in `UVec(T)` when `T` is more strictly aligned than a pointer.
- `uvec_equals` on `UVec(ulib_float)` comparing bit patterns rather than values.
- `uvec_foreach_reverse` forming a pointer before the start of the vector.
- `ustring_compare` and `ulib_mem_chr_last` mishandling bytes above 0x7F.
- `ulib_hash_int64` ignoring the upper 32 bits of the key.
- `uhash_copy_as_set` leaving a former map's values behind, which overflowed once the table grew.
- Copying an empty table resetting the destination's per-instance hash and equality functions.
- Shrinking or resizing a hash table doing nothing whenever the requested size was too small
  for its elements, rather than picking the smallest size that fits them.
- `uistream_read_all` and `uostream_write_all` mishandling partial reads and writes.
- Formatted writes to buffered output streams using the wrong stream context.
- `utime_add` with `UTIME_MONTHS` rolling over the year incorrectly.
- `utime_from_string` rejecting zero-padded fields and accepting a zero month or day.
- `utime_get_ns` overflowing on Windows.


## [0.3.2] - 2026-06-08
### Added
- Iterator type `UIter` and related API.
- `uistream_read_all` and `uostream_write_all`.
- `ulib_str_reverse`.
- `utest_assert_null`.
- Support for Zephyr RTOS.

### Changed
- `ulib_ret` error codes are now negative.
- Input and output streams can now be buffered and unbuffered transparently rather than
  requiring the creation of a new stream (see `uistream_buf`, `uistream_unbuf`, etc.).
- Renamed `*_string`, `*_buf`, `*_cstring`, `*_ustring` functions for consistency.
- `UHash` table type is now macro-expanded.

### Fixed
- Incorrect varint decoding at end of stream.


## [0.3.1] - 2025-07-06
### Added
- `ulib_ret_is_ok`, `ulib_ret_is_err`, `ulib_is_ok`, and `ulib_is_err`.
- `ulib_ret_to_name` and `ulib_ret_to_string`.
- `ulog_level_from_string` and `ulog_level_to_string`.
- `utest_assert_enum`.
- `ULIB_WARNING` and `ULIB_ERROR`.
- `ULIB_DEPRECATED_ENUM`.
- `URAND_MAX`.

### Changed
- Return value of `urand` to `ulib_uint`.
- Deprecated `uvec_ret`, `uhash_ret` and `ustream_ret` in favor of `ulib_ret`.
- Deprecated `uhset_diff_intersect` in favor of `uhset_diff` and `uhset_intersect`.
- Deprecated `uhset_add_all` in favor of `uhash_populate`.
- Deprecated `ulib_struct_init` in favor of `ulib_zero_init`.
- Renamed `ULogLevel` to `ulog_level`.

### Fixed
- Removed unused parameter in `ulib_ns`.


## [0.3.0] - 2025-06-17
### Added
- Logging system supporting events, ANSI colors, and convenient time benchmarking (`ulog`).
- Buffered IO streams (`uistream_buffered`, `uostream_buffered`).
- Variable-length integers (`*_varint`, `*_svarint`).
- Analyzer-aware assertions (`ulib_assert`).
- `uostream_reset`, and associated `reset` field to output streams.
- `uostream_write_buf`, `uostream_write_date`, `uostream_write_time_of_day`.
- `uhash_shrink`.
- `uhset_diff_intersect`, replacing `uhset_intersect`.
- `ulib_uint_ceil_log2`, `ulib_uint16_ceil_log2`, `ulib_uint32_ceil_log2`, `ulib_uint64_ceil_log2`.
- `ulib_uint_is_pow2_or_zero`.
- `ulib_neq`, `ulib_lt`, `ulib_gt`, `ulib_leq`, `ulib_geq`, `ulib_noop`.
- `ulib_stackfree`, making `ulib_stackalloc` portable by falling back to plain `malloc/free`.
- `ustring_init_null`, `ustring_init_empty`.
- `ulib_likely` and `ulib_unlikely` optimizer hints.
- `ULIB_MACRO_STRINGIZE`, `ULIB_FILE_NAME`.
- `ULIB_NORETURN` function attribute.
- `ULIB_OPTIMIZE_FOR_HOST`, `ULIB_LOG_LEVEL`, `ULIB_COLOR` CMake variables.

### Changed
- Reworked `utest`, major breaking changes.
- Reworked `uhash` internals.
- Renamed `utest_leak_*` to `uleak_detect_*`.
- Deprecated `ulib_equals` in favor of `ulib_eq`.

### Removed
- `uhset_intersect`, as it offered no way to know which elements were removed from the hash table.

### Fixed
- `UVEC_INIT`, `UVEC_INIT_EQUATABLE`, `UVEC_INIT_COMPARABLE`, `UVEC_INIT_IDENTIFIABLE`.
- Value of `ULIB_MALLOC_ALIGN` on arm64 Apple platforms.
- Miscellaneous compiler and static analyzer warnings.


## [0.2.6] - 2024-07-05
### Added
- `ustring_range`, `ustring_replacing_char`.
- `uvec_unordered_remove_range`, `uvec_unordered_remove_at`, `uvec_unordered_remove`.
- `utime_to_timezone`, `utime_now`, `utime_local`.
- `ulib_uint16_floor2`, `ulib_uint32_floor2`, `ulib_uint64_floor2`.
- `ulib_uint16_ceil2`, `ulib_uint32_ceil2`, `ulib_uint64_ceil2`.
- `ulib_uint16_log2`, `ulib_uint32_log2`, `ulib_uint64_log2`.
- `ubit_two_compl`, `ubit_first_set`.
- Hash functions: `ulib_hash_int`, `ulib_hash_int8`, `ulib_hash_int16`, `ulib_hash_int32`,
  `ulib_hash_int64`, `ulib_hash_ptr`, `ulib_hash_alloc_ptr`, `ulib_hash_str`, `ulib_hash_kr2`,
  `ulib_hash_mem_kr2`, `ulib_hash_djb2`, `ulib_hash_djb2_mem`, `ulib_hash_combine`.
- Ability to control the hash function used by `UString`: `ustring_hash_func`.
- Equality functions: `ulib_equals`, `ulib_str_equals`.
- C/C++ compatible struct initialization: `ulib_struct_init`.
- Deprecation macros: `ULIB_DEPRECATED`, `ULIB_DEPRECATED_MACRO`.
- Warning suppression macros: `ULIB_SUPPRESS_BEGIN`, `ULIB_SUPPRESS`,
  `ULIB_SUPPRESS_END`, `ULIB_SUPPRESS_ONE`.

### Changed
- Deprecated `uhash_identical`, `uhash_str_equals`, `uhash_int8_hash`, `uhash_int16_hash`,
  `uhash_int32_hash`, `uhash_int64_hash`, `uhash_ptr_hash`, `uhash_combine_hash`.
- Renamed `uvec_*_sorted` functions to `uvec_sorted_*`.
- Renamed `uvec_remove_all` to `uvec_clear`.
- Renamed `utime_normalize_to_utc` to `utime_to_utc`.

### Removed
- `UVEC_INDEX_OF_THRESH`.

### Fixed
- Miscellaneous compiler and static analyzer warnings.


## [0.2.5] - 2024-01-26
### Added
- Heap queue functionality (`uvec_max_heapq_*`, `uvec_min_heapq_*`).
- `urand_float`, `urand_float_range`, `urand_shuffle`.
- `uvec_shuffle`.
- `ulib_analyzer_assert`.
- `ULIB_MACRO_CONCAT`.

### Changed
- `uvec_pop` now accounts for empty vectors.
- Improved portability of `ulib_stackalloc`.
- Improved the documentation.
- Reworked header structure.

### Fixed
- Ensure null-termination of strings returned by `ustrbuf_to_ustring`.

## [0.2.4] - 2023-12-14
### Added
- `uvec_assign`, `uvec_wrap`, `uvec_remove_range`, `uvec_insert_range`.
- `ulib_mem_chr_last`, `ulib_mem_mem`, `ulib_mem_mem_last`.
- `ulib_stackalloc`.
- `ULIB_PURE`, `ULIB_CONST`.
- `UVEC_SORT_STACK_SIZE`, `UVEC_SORT_INSERTION_THRESH`,
  `UVEC_INDEX_OF_THRESH`, `UVEC_BINARY_SEARCH_THRESH`.
- `ULIB_TINY` and `ULIB_HUGE` CMake options.
- Ability to install the library.

### Changed
- Renamed `ULIB_PUBLIC` to `ULIB_API`.
- Replaced the `uvec_get_range` family of functions with `uvec_view`.
- Improved the Small String Optimization (SSO) and Small Buffer Optimization (SBO).
- Improved performance of `UVec` lookup and sorting.
- Improved performance of `UString` and `UVec` comparisons.
- Relicensed under the ISC license.

### Removed
- `ulib_vla`, `ulib_vla_deinit`.
- `ULIB_PRIVATE`.
- `ULIB_EMBEDDED` CMake option.

### Fixed
- `urand_range` returning out-of-bounds values for 2 byte integers.

## [0.2.3] - 2023-05-31
### Added
- `ulib_ret`.
- `ustring_is_upper`, `ustring_is_lower`, `ustring_to_upper`, `ustring_to_lower`.
- `ulib_str_is_upper`, `ulib_str_is_lower`, `ulib_str_to_upper`, `ulib_str_to_lower`.
- `ulib_char_is_upper`, `ulib_char_is_lower`, `ulib_char_to_upper`, `ulib_char_to_lower`.
- `ustring_to_int`, `ustring_to_uint`, `ustring_to_float`.
- `ulib_str_to_int`, `ulib_str_to_uint`, `ulib_str_to_float`.

### Changed
- Return type of `ustring_deinit_return_data`.

### Fixed
- Warnings on platforms with unsigned enum types.

## [0.2.2] - 2023-01-17
### Fixed
- Invalid pointer deallocation in `ustrbuf_to_ustring`.
- Division by zero in `urand_range`.
- Uninitialized `read` and `written` out parameters in `ustream` API.
- Leaked `va_list` in `ustream_multi_writef`.

## [0.2.1] - 2022-12-07
### Added
- `uostream_stderr`.
- `ubit_range`, `ubit_overwrite`, `ubit_lshift`, `ubit_rshift`.
- `ustring_assign_buf`, `ustring_copy_buf`, `ustring_wrap_buf`.
- `ustring_index_of_last`, `ustring_find_last`.

### Changed
- Reworked and renamed bitmask API from `UFlags` to `UBit`.
- Slightly optimized `ustrbuf_to_ustring` in case of small strings.

### Fixed
- Out-of-bounds write in `ustrbuf_to_ustring`.

## [0.2.0] - 2022-11-03
### Added
- Support for Arduino boards.
- Random number and string generators (`urand.h`).
- Per-instance hash and equality support for `UHash` (API identified by the `_pi` suffix).
- `uhash_is_map`, `uhash_size`, `uhash_next`.
- `uvec_move`, `uhash_move`.
- `uvec_get_range`, `uvec_get_range_from`, `uvec_get_range_to`.
- `uistream_std`, `uostream_std`, `uostream_null`.
- `USTREAM_ERR` enum value.
- `ULIB_LIBRARY_TYPE` CMake variable.

### Changed
- All `UVec` and `UHash` functions now require the type argument for consistency.
- `uvec_count` and `uhash_count` do not account for NULL anymore.
- `uvec_foreach` and `uhash_foreach` have been reworked, allowing their bodies to be debugged.
- `uvec_shrink` and `uvec_reserve` do not over-allocate anymore.
- Signature of `ustring_deinit` functions.

### Removed
- `uvec_first_index_where`, `uvec_qsort`, `uvec_qsort_range`,
  `uvec_iterate`, `uvec_iterate_reverse`.
- `uhash_foreach_key`, `uhash_foreach_value`.
- `uvec_alloc`, `uvec_free`, `uhset_alloc`, `uhmap_alloc`, `uhash_free`.
- `uostream_to_null`.
- `ULIB_STATIC`, `ULIB_SHARED` and `ULIB_OBJECT` CMake variables.

### Fixed
- Compilation in C++ projects.
- Out-of-bounds read in `uvec_index_of_sorted`.

## [0.1.4] - 2022-04-27
### Added
- `ustring_assign`, `ustring_copy` and `ustring_wrap` initializers.
- `ustring_size`, `ustring_length` and `ustring_data`.
- `ustrbuf_size`, `ustrbuf_length` and `ustrbuf_data`.
- `ustring_deinit_return_data`.
- `uistream_from_strbuf`, `uistream_from_string` and `uistream_from_ustring`.
- `uostream_to_multi` and `uostream_add_substream`.

### Changed
- Reworked the internals of `UString`.
- Renamed `UVec` and `UString` fields to better signal that they are private.
- Renamed `uvec_reserve_capacity` to `uvec_reserve`.
- Renamed `uvec_storage` to `uvec_data`.
- Renamed `uvec_capacity` to `uvec_size`.
- Renamed `ustring_copy` to `ustring_dup`.
- Renamed `ustring_init_literal` to `ustring_copy_literal`.
- Signature of `ustrbuf_deinit`.

### Removed
- `ustring_init`.

### Fixed
- Parentheses in `utime_is_leap_year`.
- `ulib_float_prev` broken for negative values.

## [0.1.3] - 2022-02-09
### Added
- `uvec_decl` and `uhash_decl`.
- `uvec_capacity`.

### Changed
- Renamed `utime_interval_convert_string` to `utime_interval_to_string`.
- Signature of `uvec_storage`, `uvec_get`, `uvec_set`, `uvec_first` and `uvec_last`.
- `UVec` now stores elements inside its storage pointer when possible.

### Removed
- `uvec_struct` and `uhash_struct`.
- `uvec_uint` and `uhash_uint`.

### Fixed
- Potential memory leaks due to missing `ustrbuf_deinit`.
- Docs for `ustring_index_of` and `ustring_find`.

## [0.1.2] - 2022-02-01
### Added
- `uostream_write_string`, `uostream_write_time`,
  `uostream_write_time_interval`, `uostream_write_version`.
- `uversion_to_string`.

### Changed
- Renamed `utime_interval_convert_string` to `utime_interval_to_string`.

### Fixed
- Date and time format for `utime_to_string`.

## [0.1.1] - 2022-01-27
### Added
- Datetime type: `UTime`.
- Builtin UVec types: `UVec(ulib_byte)`, `UVec(ulib_int)`, `UVec(ulib_uint)`,
  `UVec(ulib_float)`, `UVec(ulib_ptr)`, `UVec(UString)`.
- Builtin UHash types: `UHash(ulib_int)`, `UHash(ulib_uint)`, `UHash(ulib_ptr)`,
  `UHash(UString)`.

### Changed
- Renamed `utime_unit` enum values.
- Renamed `utime_unit_auto`, `utime_convert` and `utime_convert_string` to
  `utime_interval_unit_auto`, `utime_interval_convert` and `utime_interval_convert_string`.

### Fixed
- Use `FLT_TRUE_MIN` and `DBL_TRUE_MIN` to define `ULIB_FLT_MIN`.

## [0.1.0] - 2021-12-15
### Added
- Numeric types: `ulib_int`, `ulib_uint`, `ulib_float`, `ulib_byte`.
- String types: `UString`, `UStrBuf`.
- IO streams: `UIStream`, `UOStream`.
- Collections: `UHash`, `UVec`.
- Versioning: `UVersion`.
- Bitmask manipulation primitives.
- Custom allocators.
- Time measurement utilities.
- Test utilities.
- Miscellaneous helper macros.


[unreleased]: https://github.com/ivanobilenchi/ulib/compare/stable...HEAD
[0.3.2]: https://github.com/ivanobilenchi/ulib/compare/v0.3.1...v0.3.2
[0.3.1]: https://github.com/ivanobilenchi/ulib/compare/v0.3.0...v0.3.1
[0.3.0]: https://github.com/ivanobilenchi/ulib/compare/v0.2.6...v0.3.0
[0.2.6]: https://github.com/ivanobilenchi/ulib/compare/v0.2.5...v0.2.6
[0.2.5]: https://github.com/ivanobilenchi/ulib/compare/v0.2.4...v0.2.5
[0.2.4]: https://github.com/ivanobilenchi/ulib/compare/v0.2.3...v0.2.4
[0.2.3]: https://github.com/ivanobilenchi/ulib/compare/v0.2.2...v0.2.3
[0.2.2]: https://github.com/ivanobilenchi/ulib/compare/v0.2.1...v0.2.2
[0.2.1]: https://github.com/ivanobilenchi/ulib/compare/v0.2.0...v0.2.1
[0.2.0]: https://github.com/ivanobilenchi/ulib/compare/v0.1.4...v0.2.0
[0.1.4]: https://github.com/ivanobilenchi/ulib/compare/v0.1.3...v0.1.4
[0.1.3]: https://github.com/ivanobilenchi/ulib/compare/v0.1.2...v0.1.3
[0.1.2]: https://github.com/ivanobilenchi/ulib/compare/v0.1.1...v0.1.2
[0.1.1]: https://github.com/ivanobilenchi/ulib/compare/v0.1.0...v0.1.1
[0.1.0]: https://github.com/ivanobilenchi/ulib/compare/base...v0.1.0
