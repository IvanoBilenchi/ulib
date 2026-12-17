================================
Welcome to uLib's documentation!
================================

*uLib* is a modern library for C applications. It provides:

- Generic, type-safe containers: vectors, hash tables and intrusive linked lists.
- Strings, string buffers, and input and output streams.
- Concurrency: threads, atomics, locks and other synchronization primitives, through an API
  that keeps building when concurrency is disabled.
- Logging, unit testing, memory leak detection and performance measurement.
- Time, random numbers, platform detection and other utilities.

It is portable, from desktop operating systems to microcontrollers, and configurable at build
time.

.. toctree::
   :caption: Getting started

   howto/building
   howto/concepts
   howto/examples
   howto/options
   howto/zephyr

.. rst-class:: two-col two-col-break-l2
.. toctree::
   :caption: API docs

   api/library
   api/number
   api/string
   api/collection
   api/iter
   api/stream
   api/compression
   api/time
   api/metrics
   api/rand
   api/alloc
   api/macros
   api/logging
   api/concurrency
   api/test
