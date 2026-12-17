========
Concepts
========

A few conventions apply across the whole library. Knowing them makes the rest of the
documentation easier to follow, and the :doc:`examples` show each of them in practice.

Initialization
==============

Call :func:`ulib_init` before any other function of the library. Initialization can fail, so
check its return code. Once you are done with the library, :func:`ulib_deinit` releases its
resources. Calling it is optional on multiprogramming operating systems, which reclaim them when
the process exits:

.. code-block:: c

   int main(void) {
       if (ulib_is_err(ulib_init())) return EXIT_FAILURE;
       // ...
       ulib_deinit();
       return EXIT_SUCCESS;
   }

Error handling
==============

Functions that can fail return a :type:`ulib_ret` code. :enumerator:`ULIB_OK` signals success,
negative codes such as :enumerator:`ULIB_ERR_MEM` signal errors, and :enumerator:`ULIB_NO`
signals an operation that did not succeed as part of its normal execution, such as inserting a
key that is already in a set. Test codes with :macro:`ulib_is_ok` and :macro:`ulib_is_err`, and
turn them into readable descriptions via :func:`ulib_ret_to_string`.

Functions that return an object instead of a code signal failure through a null value, as
:func:`ustring_is_null` does for strings.

Resource ownership
==================

Types that own resources, such as strings, vectors and streams, are plain structs. They are
returned or initialized by a function, and must be released through the matching ``deinit``
function, such as :func:`ustring_deinit` or :func:`uostream_deinit`.

Some functions instead create objects that reference memory owned by someone else: wrapped
strings and vectors, such as those returned by :func:`ustring_wrap` and :macro:`uvec_wrap`, must
not be deinitialized, and must not outlive the memory they reference.

Generic containers
==================

Containers such as :type:`UVec` and :type:`UHSet` are macros that generate a distinct type, and
its functions, for each element type. Their API takes the element type as its first argument:

.. code-block:: c

   UVec(ulib_int) vec = uvec(ulib_int);
   uvec_push(ulib_int, &vec, 42);

uLib provides builtin instances for its own types, such as :type:`ulib_int` and :type:`UString`, and
for untyped pointers through :type:`ulib_ptr`. Other types must be generated before use, as shown in
the :ref:`examples <examples>`. Since generated identifiers are built from the type name, it must be
a single identifier: use a ``typedef`` for pointers and structs.

Numeric types
=============

The width of :type:`ulib_int`, :type:`ulib_uint` and :type:`ulib_float` is chosen at build time,
and :type:`ulib_uint` also bounds the size of containers and strings. Print them through the
provided format macros, such as :macro:`ULIB_INT_FMT`, rather than a fixed format.

Build-time configuration
========================

Much of uLib's behavior is chosen when it is built, through the options described in
:doc:`options`. In particular, the concurrency API remains available when concurrency is
disabled, so code that uses it builds either way.
