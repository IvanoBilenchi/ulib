=============
Build options
=============

uLib is configured at build time through CMake cache variables. Pass them on the command line
(``-DULIB_TYPES=TINY``), edit them with ``ccmake``, or ``set`` them before ``add_subdirectory``
when vendoring the library.

Most options become preprocessor definitions, and those that affect the public headers are
attached to the ``ulib`` target, so CMake propagates them to anything that links against it.
If you link a prebuilt uLib through other means, compile your code with the same definitions
the library was built with.

Library
=======

``ULIB_LIBRARY_TYPE``
   ``STATIC`` *(default)*, ``SHARED`` or ``OBJECT``. Always ``OBJECT`` under Zephyr.

``ULIB_TYPES``
   ``NORMAL`` *(default)*, ``TINY`` or ``HUGE``. Width of the library's numeric types:

   ===================== ============ ============ ============
   Type                  ``TINY``     ``NORMAL``   ``HUGE``
   ===================== ============ ============ ============
   :type:`ulib_int`      ``int16_t``  ``int32_t``  ``int64_t``
   :type:`ulib_uint`     ``uint16_t`` ``uint32_t`` ``uint64_t``
   :type:`ulib_float`    ``float``    ``double``   ``double``
   ===================== ============ ============ ============

   Containers and strings count their elements with :type:`ulib_uint`, so this also bounds their
   size: ``TINY`` trades a 65535 element limit for smaller objects on memory constrained targets.

``ULIB_LTO``
   ``ON`` *(default)* or ``OFF``. Enables link-time optimization, if the compiler supports it.

``ULIB_OPTIMIZE_FOR_HOST``
   ``OFF`` *(default)* or ``ON``. Optimizes for the CPU of the build machine
   (``-march=native`` or equivalent). Ignored when cross-compiling. Keep it off for binaries
   meant to run on other machines.

Concurrency
===========

Except for ``ULIB_LARGE_THREAD_ID``, these options have no effect when concurrency is off.

``ULIB_CONCURRENCY``
   ``ON`` or ``OFF``. Defaults to ``ON``, except for Zephyr (see :doc:`zephyr`) and
   bare-metal targets (``CMAKE_SYSTEM_NAME`` set to ``Generic``). Targets that cannot support
   concurrency never get it, regardless of this option: check :macro:`ULIB_CONCURRENCY` in code.

   With concurrency off, the concurrency API remains available, so that code using it builds
   either way:

   - Atomics become plain loads and stores, locks are no-ops, and :func:`uthread_start` runs
     the thread body inline, to completion.
   - Events, semaphores and latches keep working single-threaded: a wait succeeds if the event
     is already set, permits were already posted, or the count already reached zero.
   - Conditions and barriers cannot, as only another thread could satisfy their waits. Their
     initializers return :enumerator:`ULIB_ERR_UNSUPPORTED`, and every other operation is a no-op.
     Prefer :type:`ULatch` over :type:`UBarrier` in code that must build both ways.

``ULIB_LOCK_ADAPTIVE_SPIN``
   ``ON`` *(default)* or ``OFF``. Lets contended locks spin briefly before sleeping. Turn it off
   on single core targets, where the lock holder cannot make progress while another thread
   spins.

``ULIB_NATIVE_FUTEX``
   ``ON`` *(default)* or ``OFF``. Puts blocked threads to sleep through the platform's native
   wait primitive, where it has one. When off, uLib uses a portable fallback instead.

``ULIB_EXPECTED_THREADS``
   Integer between 4 and 256, defaults to 16. How many threads are expected to be blocked at
   once, across all synchronization primitives. Higher values use more memory, and scale better
   when many threads block at once. Unrelated to the number of cores.

``ULIB_THREAD_STACK_SIZE``
   Positive integer, defaults to 2048. Stack size, in bytes, of the threads uLib allocates
   stacks for itself. Only relevant on platforms where it has to, such as Zephyr
   (see :doc:`zephyr`).

``ULIB_LARGE_THREAD_ID``
   ``OFF`` *(default)* or ``ON``. Makes :type:`UThreadId` 64 bits wide instead of 32.
   Identifiers are never reused, so this bounds how many threads may request one over the
   lifetime of the process.

Diagnostics
===========

``ULIB_ASSERTIONS``
   ``AUTO`` *(default)*, ``ON`` or ``OFF``. Enables assertions (:macro:`ULIB_ASSERT`) in uLib's
   own sources. ``AUTO`` enables them unless ``NDEBUG`` is defined, as it is in release builds.

``ULIB_LOG_LEVEL``
   ``TRACE``, ``DEBUG``, ``PERF``, ``INFO`` *(default)*, ``WARN``, ``ERROR``, ``FATAL`` or
   ``OFF``. Initial level of loggers, which can still be changed at runtime through
   :member:`ULog.level`. ``OFF`` compiles logging out.

``ULIB_COLOR``
   ``ON`` *(default)* or ``OFF``. Enables colored log output.

``ULIB_LEAKS``
   ``OFF`` *(default)* or ``ON``. Routes allocations made through :func:`ulib_malloc` and friends,
   both in uLib and in the code that links against it, through a leak tracker. Detection runs
   between :func:`uleak_detect_start` and :func:`uleak_detect_end`. Takes precedence over the
   heap allocator overrides.

``ULIB_SANITIZERS``
   List of sanitizers to enable, among ``address``, ``undefined`` and ``thread``. Empty by
   default. Applied to uLib and to the code that links against it.

Customization
=============

``ULIB_OVERRIDE_MALLOC``, ``ULIB_OVERRIDE_CALLOC``, ``ULIB_OVERRIDE_REALLOC``, ``ULIB_OVERRIDE_FREE``
   Name of a function or macro to use in place of the standard heap allocator, through
   :func:`ulib_malloc`, :func:`ulib_calloc`, :func:`ulib_realloc` and :func:`ulib_free`.
   Empty by default.

``ULIB_OVERRIDE_STACKALLOC``, ``ULIB_OVERRIDE_STACKFREE``
   Name of a function or macro to use in place of :func:`ulib_stackalloc` and
   :func:`ulib_stackfree`.

``ULIB_USER_HEADERS``
   List of headers force-included in uLib's sources and in the code that links against it.

``ULIB_USER_SOURCES``
   List of source files compiled into uLib.

The last two are where overrides are declared and defined:

.. code-block:: cmake

   set(ULIB_OVERRIDE_MALLOC my_malloc)
   set(ULIB_OVERRIDE_FREE my_free)
   set(ULIB_USER_HEADERS "${CMAKE_CURRENT_SOURCE_DIR}/my_alloc.h")
   set(ULIB_USER_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/my_alloc.c")
   add_subdirectory("lib/ulib")

Development
===========

``ULIB_TESTS``, ``ULIB_BENCHMARKS``, ``ULIB_EXAMPLES``
   Enable the test, benchmark and example targets. On by default only when uLib is the
   top-level project. With tests enabled, the examples also run as tests.

``ULIB_CPP_TESTS``
   ``OFF`` *(default)* or ``ON``. Compiles the tests as C++, checking that the public headers
   are valid C++.

``ULIB_DOCS``
   ``OFF`` *(default)* or ``ON``. Enables the documentation targets.

``ULIB_CLANG_TIDY``
   ``OFF`` *(default)* or ``ON``. Runs clang-tidy on uLib's sources as part of the build.
